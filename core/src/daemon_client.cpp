#include "mpmd_gui/daemon_client.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>
#include <utility>

namespace mpmd_gui {
namespace {

constexpr std::size_t max_command_size = 128;
constexpr std::size_t max_response_size = 4096;

std::string system_error(const char* operation)
{
    return std::string(operation) + ": " + std::strerror(errno);
}

bool parse_bool(const std::string& value, bool& result)
{
    if (value == "0") {
        result = false;
        return true;
    }
    if (value == "1") {
        result = true;
        return true;
    }
    return false;
}

bool parse_status(const std::string& response,
                  DaemonStatus& status,
                  std::string& error)
{
    bool have_posture = false;
    bool have_mode = false;
    bool have_modifier = false;
    bool have_automatic = false;
    bool have_orientation = false;

    std::size_t start = 0;
    while (start < response.size()) {
        const auto end = response.find('\n', start);
        const auto line_end = end == std::string::npos ? response.size() : end;
        const auto line = response.substr(start, line_end - start);
        const auto separator = line.find('=');

        if (separator == std::string::npos) {
            error = "Malformed STATUS response";
            return false;
        }

        const auto key = line.substr(0, separator);
        const auto value = line.substr(separator + 1);

        if (key == "posture") {
            status.posture = value;
            have_posture = true;
        } else if (key == "mode") {
            if (value == "automatic") {
                status.mode = RotationMode::automatic;
            } else if (value == "manual") {
                status.mode = RotationMode::manual;
            } else if (value == "hold_to_rotate") {
                status.mode = RotationMode::hold_to_rotate;
            } else {
                error = "Unknown rotation mode in STATUS response";
                return false;
            }
            have_mode = true;
        } else if (key == "modifier_held") {
            if (!parse_bool(value, status.modifier_held)) {
                error = "Invalid modifier_held value in STATUS response";
                return false;
            }
            have_modifier = true;
        } else if (key == "automatic_enabled") {
            if (!parse_bool(value, status.automatic_enabled)) {
                error = "Invalid automatic_enabled value in STATUS response";
                return false;
            }
            have_automatic = true;
        } else if (key == "orientation") {
            status.orientation = value;
            have_orientation = true;
        }

        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }

    if (!have_posture || !have_mode || !have_modifier ||
        !have_automatic || !have_orientation) {
        error = "Incomplete STATUS response";
        return false;
    }

    return true;
}

}

const char* to_string(RotationMode mode) noexcept
{
    switch (mode) {
    case RotationMode::automatic: return "automatic";
    case RotationMode::manual: return "manual";
    case RotationMode::hold_to_rotate: return "hold_to_rotate";
    }
    return "";
}

DaemonClient::DaemonClient(std::string socket_path)
    : socket_path_(std::move(socket_path))
{
    if (socket_path_.empty()) {
        const char* runtime_dir = std::getenv("XDG_RUNTIME_DIR");
        if (runtime_dir && *runtime_dir) {
            socket_path_ = std::string(runtime_dir) + "/getac-mpmd.sock";
        }
    }
}

DaemonResult DaemonClient::request(const std::string& command,
                                   std::string& response) const
{
    if (socket_path_.empty()) {
        return {false, "XDG_RUNTIME_DIR is not set and no socket path was supplied"};
    }

    if (command.empty() || command.size() > max_command_size) {
        return {false, "Command exceeds daemon protocol limit"};
    }

    if (socket_path_.size() >= sizeof(sockaddr_un::sun_path)) {
        return {false, "Daemon socket path is too long"};
    }

    const int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        return {false, system_error("socket")};
    }

    timeval timeout{};
    timeout.tv_sec = 3;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    std::memcpy(address.sun_path, socket_path_.c_str(),
                socket_path_.size() + 1);

    if (connect(fd, reinterpret_cast<sockaddr*>(&address),
                sizeof(address)) != 0) {
        const auto error = system_error("connect");
        close(fd);
        return {false, error};
    }

    const std::string wire_command = command + "\n";
    std::size_t sent = 0;

    while (sent < wire_command.size()) {
        const auto count = send(fd, wire_command.data() + sent,
                                wire_command.size() - sent, MSG_NOSIGNAL);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            const auto error = system_error("send");
            close(fd);
            return {false, error};
        }
        if (count == 0) {
            close(fd);
            return {false, "Daemon closed connection while sending command"};
        }
        sent += static_cast<std::size_t>(count);
    }

    response.clear();
    char buffer[256];

    while (true) {
        const auto count = recv(fd, buffer, sizeof(buffer), 0);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            const auto error = system_error("recv");
            close(fd);
            return {false, error};
        }
        if (count == 0) {
            break;
        }
        if (response.size() + static_cast<std::size_t>(count) >
            max_response_size) {
            close(fd);
            return {false, "Daemon response exceeds client limit"};
        }
        response.append(buffer, static_cast<std::size_t>(count));
    }

    close(fd);

    if (response.rfind("ERR ", 0) == 0) {
        while (!response.empty() &&
               (response.back() == '\n' || response.back() == '\r')) {
            response.pop_back();
        }
        return {false, response};
    }

    return {true, {}};
}

StatusResult DaemonClient::status() const
{
    std::string response;
    const auto result = request("STATUS", response);

    if (!result.ok) {
        return {false, {}, result.error};
    }

    DaemonStatus parsed;
    std::string error;

    if (!parse_status(response, parsed, error)) {
        return {false, {}, error};
    }

    return {true, std::move(parsed), {}};
}

DaemonResult DaemonClient::set_mode(RotationMode mode) const
{
    const std::string command = std::string("SET_MODE ") + to_string(mode);
    std::string response;
    const auto result = request(command, response);

    if (!result.ok) {
        return result;
    }
    if (response != "OK\n") {
        return {false, "Unexpected daemon response: " + response};
    }

    return {true, {}};
}

DaemonResult DaemonClient::set_modifier_held(bool held) const
{
    std::string response;
    const auto result = request(held ? "SET_MODIFIER 1" : "SET_MODIFIER 0",
                                response);

    if (!result.ok) {
        return result;
    }
    if (response != "OK\n") {
        return {false, "Unexpected daemon response: " + response};
    }

    return {true, {}};
}

}
