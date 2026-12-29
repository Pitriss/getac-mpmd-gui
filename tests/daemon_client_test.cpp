#include "mpmd_gui/daemon_client.hpp"

#include <atomic>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

using namespace mpmd_gui;

class FakeServer {
public:
    FakeServer(std::string expected, std::string response)
        : expected_(std::move(expected)), response_(std::move(response))
    {
        char dir[] = "/tmp/mpmd-gui-test-XXXXXX";
        char* p = mkdtemp(dir);
        if (!p) throw std::runtime_error("mkdtemp failed");
        directory_ = p;
        path_ = directory_ + "/socket";

        fd_ = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd_ < 0) throw std::runtime_error("socket failed");

        sockaddr_un address{};
        address.sun_family = AF_UNIX;
        std::memcpy(address.sun_path, path_.c_str(), path_.size() + 1);

        if (bind(fd_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) ||
            listen(fd_, 1))
            throw std::runtime_error("bind/listen failed");

        worker_ = std::thread([this] { serve(); });
    }

    ~FakeServer()
    {
        finish();
        if (fd_ >= 0) close(fd_);
        unlink(path_.c_str());
        rmdir(directory_.c_str());
    }

    const std::string& path() const { return path_; }

    bool finish()
    {
        if (worker_.joinable()) worker_.join();
        return command_ok_;
    }

private:
    void serve()
    {
        int client = accept(fd_, nullptr, nullptr);
        if (client < 0) {
            command_ok_ = false;
            return;
        }

        std::string command;
        char c;
        while (recv(client, &c, 1, 0) == 1) {
            if (c == '\n') break;
            if (c != '\r') command += c;
        }
        command_ok_ = command == expected_;

        std::size_t offset = 0;
        while (offset < response_.size()) {
            auto n = send(client, response_.data() + offset,
                          response_.size() - offset, MSG_NOSIGNAL);
            if (n <= 0) break;
            offset += static_cast<std::size_t>(n);
        }
        close(client);
    }

    std::string expected_, response_, directory_, path_;
    int fd_{-1};
    std::thread worker_;
    std::atomic<bool> command_ok_{false};
};

int failures = 0;

void check(bool ok, const std::string& name)
{
    std::cout << (ok ? "PASS: " : "FAIL: ") << name << '\n';
    if (!ok) ++failures;
}

void test_status()
{
    FakeServer server("STATUS",
        "posture=TABLET\nmode=automatic\nmodifier_held=0\n"
        "automatic_enabled=1\norientation=LANDSCAPE\n");
    DaemonClient client(server.path());
    auto r = client.status();

    check(server.finish(), "STATUS command");
    check(r.ok, "STATUS parsed");
    check(r.status.posture == "TABLET", "posture");
    check(r.status.mode == RotationMode::automatic, "mode");
    check(!r.status.modifier_held, "modifier state");
    check(r.status.automatic_enabled, "automatic enabled");
    check(r.status.orientation == "LANDSCAPE", "orientation");
}

void test_mode(RotationMode mode)
{
    FakeServer server("SET_MODE " + std::string(to_string(mode)), "OK\n");
    DaemonClient client(server.path());
    auto r = client.set_mode(mode);
    check(server.finish(), std::string(to_string(mode)) + " command");
    check(r.ok, std::string(to_string(mode)) + " acknowledgement");
}

void test_modifier(bool held)
{
    FakeServer server(held ? "SET_MODIFIER 1" : "SET_MODIFIER 0", "OK\n");
    DaemonClient client(server.path());
    auto r = client.set_modifier_held(held);
    check(server.finish(), "modifier command");
    check(r.ok, "modifier acknowledgement");
}

int main()
{
    try {
        test_status();
        test_mode(RotationMode::automatic);
        test_mode(RotationMode::manual);
        test_mode(RotationMode::hold_to_rotate);
        test_modifier(true);
        test_modifier(false);

        {
            FakeServer server("STATUS", "posture=TABLET\nmode=unknown\n");
            DaemonClient client(server.path());
            auto r = client.status();
            check(server.finish(), "malformed status command");
            check(!r.ok, "malformed status rejected");
        }

        {
            FakeServer server("SET_MODE manual", "ERR unknown command\n");
            DaemonClient client(server.path());
            auto r = client.set_mode(RotationMode::manual);
            check(server.finish(), "error response command");
            check(!r.ok, "daemon error rejected");
        }

        {
            DaemonClient client("/tmp/mpmd-gui-nonexistent-socket");
            check(!client.status().ok, "unavailable daemon reported");
        }
    } catch (const std::exception& e) {
        std::cerr << "Test setup error: " << e.what() << '\n';
        return 2;
    }

    std::cout << "Failures: " << failures << '\n';
    return failures ? 1 : 0;
}
