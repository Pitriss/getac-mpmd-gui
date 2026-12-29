#pragma once

#include <string>

namespace mpmd_gui {

enum class RotationMode {
    automatic,
    manual,
    hold_to_rotate
};

struct DaemonStatus {
    std::string posture;
    RotationMode mode{RotationMode::automatic};
    bool modifier_held{false};
    bool automatic_enabled{false};
    std::string orientation;
};

struct DaemonResult {
    bool ok{false};
    std::string error;
};

struct StatusResult {
    bool ok{false};
    DaemonStatus status;
    std::string error;
};

const char* to_string(RotationMode mode) noexcept;

class DaemonClient {
public:
    explicit DaemonClient(std::string socket_path = {});

    StatusResult status() const;
    DaemonResult set_mode(RotationMode mode) const;
    DaemonResult set_modifier_held(bool held) const;

private:
    DaemonResult request(const std::string& command,
                         std::string& response) const;

    std::string socket_path_;
};

}
