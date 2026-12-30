// SPDX-License-Identifier: MIT
// Transport protocol (SAE J1939-21) for messages of 9..1785 bytes.
//
//  * BAM (broadcast): TP.CM_BAM followed by TP.DT packets, no handshake.
//  * RTS/CTS (destination specific): the receiver paces the sender with CTS and
//    confirms with End-of-Message Acknowledgment.
//
// Everything uses fixed-size storage: no heap allocation after construction.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "j1939/can_frame.hpp"

namespace j1939 {

namespace tp {

inline constexpr std::uint16_t kMaxSize = 1785;  // 255 packets x 7 bytes

enum class Control : std::uint8_t {
    Rts = 16,
    Cts = 17,
    EndOfMsgAck = 19,
    Bam = 32,
    Abort = 255,
};

enum class AbortReason : std::uint8_t {
    AlreadyInSession = 1,
    NoResources = 2,
    Timeout = 3,
    BadSequence = 7,
};

constexpr std::size_t packet_count(std::size_t size) noexcept { return (size + 6) / 7; }

/// Builds the TP.CM_BAM frame plus all TP.DT frames for a broadcast message.
/// Returns the number of frames written to `out` (0 if the message does not fit or
/// `out` is too small: it needs packet_count(size) + 1 entries).
std::size_t make_bam(std::uint32_t pgn, std::span<const std::uint8_t> data, std::uint8_t source,
                     std::span<CanFrame> out, std::uint8_t priority = 7) noexcept;

}  // namespace tp

/// A reassembled multi-packet message.
struct Message {
    std::uint32_t pgn{0};
    std::uint8_t source{0};
    std::uint8_t destination{0};
    std::uint16_t size{0};
    std::array<std::uint8_t, tp::kMaxSize> data{};

    std::span<const std::uint8_t> payload() const noexcept { return {data.data(), size}; }
};

class MessageHandler {
public:
    virtual ~MessageHandler() = default;
    virtual void on_message(const Message& message) = 0;
};

/// Receives BAM and RTS/CTS transfers addressed to `own_address` (or broadcast).
class TransportReceiver {
public:
    static constexpr std::size_t kMaxSessions = 4;
    static constexpr std::uint32_t kT1Ms = 750;  ///< max gap between TP.DT packets

    TransportReceiver(std::uint8_t own_address, FrameSink& sink, MessageHandler& handler) noexcept;

    void set_address(std::uint8_t address) noexcept { own_address_ = address; }
    void on_frame(const CanFrame& frame, std::uint32_t now_ms);
    /// Drops (and for RTS/CTS, aborts) sessions that timed out.
    void tick(std::uint32_t now_ms);
    std::size_t active_sessions() const noexcept;

private:
    struct Session {
        bool active{false};
        bool broadcast{false};
        std::uint8_t source{0};
        std::uint32_t pgn{0};
        std::uint16_t size{0};
        std::uint8_t total_packets{0};
        std::uint8_t next_seq{1};
        std::uint8_t window_end{0};    ///< last packet number allowed by the current CTS
        std::uint8_t max_per_cts{0xFF};
        std::uint32_t last_ms{0};
        Message message{};
    };

    void on_connection_management(const CanFrame& frame, std::uint8_t source, std::uint8_t destination,
                                  std::uint32_t now_ms);
    void on_data(const CanFrame& frame, std::uint8_t source, std::uint8_t destination, std::uint32_t now_ms);
    Session* find(std::uint8_t source, bool broadcast) noexcept;
    Session* allocate() noexcept;
    void send_cts(Session& s);
    void send_end_of_msg_ack(const Session& s);
    void send_abort(std::uint8_t to, std::uint32_t pgn, tp::AbortReason reason);
    void complete(Session& s);

    std::uint8_t own_address_;
    FrameSink& sink_;
    MessageHandler& handler_;
    std::array<Session, kMaxSessions> sessions_{};
};

}  // namespace j1939
