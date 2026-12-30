// SPDX-License-Identifier: MIT
#pragma once

#include <array>
#include <cstdint>

namespace j1939 {

/// A classic CAN frame with a 29-bit (extended) identifier, as used by J1939.
struct CanFrame {
    std::uint32_t id{0};               ///< 29-bit identifier (no flag bits)
    std::uint8_t dlc{0};               ///< data length code, 0..8
    std::array<std::uint8_t, 8> data{};
};

/// Something frames can be sent to: a real bus, a test double, a log.
class FrameSink {
public:
    virtual ~FrameSink() = default;
    /// Returns false if the frame could not be queued.
    virtual bool send(const CanFrame& frame) = 0;
};

}  // namespace j1939
