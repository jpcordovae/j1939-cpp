// SPDX-License-Identifier: MIT
// Minimal Linux SocketCAN (raw) backend. Linux only.
#pragma once

#include <optional>
#include <string>

#include "j1939/can_frame.hpp"

namespace j1939 {

class SocketCan final : public FrameSink {
public:
    /// Opens a raw CAN socket bound to `interface` (e.g. "can0", "vcan0").
    /// Throws std::system_error on failure.
    explicit SocketCan(const std::string& interface);
    ~SocketCan() override;

    SocketCan(const SocketCan&) = delete;
    SocketCan& operator=(const SocketCan&) = delete;

    bool send(const CanFrame& frame) override;

    /// Waits up to `timeout_ms` for an extended-ID frame; std::nullopt on timeout.
    std::optional<CanFrame> receive(int timeout_ms);

private:
    int fd_{-1};
};

}  // namespace j1939
