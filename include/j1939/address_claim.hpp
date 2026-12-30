// SPDX-License-Identifier: MIT
// Address claim procedure (SAE J1939-81), heap-free.
//
//  start() ──► Claiming ──(250 ms, no contention)──► Claimed
//                 │  ▲                                  │
//   lost contention│  │ won contention / re-claim       │ lost contention later
//                 ▼  │                                  ▼
//       arbitrary-capable? ── yes ──► pick next free address, claim again
//                 │
//                 no ──► CannotClaim (send Address Claimed from 0xFE)
#pragma once

#include <bitset>
#include <cstdint>

#include "j1939/can_frame.hpp"
#include "j1939/name.hpp"

namespace j1939 {

class AddressClaimer {
public:
    enum class State : std::uint8_t { Idle, Claiming, Claimed, CannotClaim };

    static constexpr std::uint32_t kClaimTimeoutMs = 250;
    /// Self-configurable address range (J1939-81 / J1939 appendix B).
    static constexpr std::uint8_t kDynamicFirst = 128;
    static constexpr std::uint8_t kDynamicLast = 247;

    AddressClaimer(const Name& name, std::uint8_t preferred_address, FrameSink& sink) noexcept;

    /// Sends the first Address Claimed message.
    void start(std::uint32_t now_ms);

    /// Feeds every received frame (any PGN; irrelevant frames are ignored).
    void on_frame(const CanFrame& frame, std::uint32_t now_ms);

    /// Call periodically to complete the 250 ms claim window.
    void tick(std::uint32_t now_ms);

    State state() const noexcept { return state_; }
    /// Current (or pending) source address; kNullAddress when we cannot claim.
    std::uint8_t address() const noexcept { return address_; }
    const Name& name() const noexcept { return name_; }

    /// Builds an Address Claimed frame for a given source address.
    static CanFrame make_claim(const Name& name, std::uint8_t source) noexcept;

private:
    void claim(std::uint8_t address, std::uint32_t now_ms);
    void handle_competing_claim(std::uint8_t their_address, std::uint64_t their_name, std::uint32_t now_ms);
    void handle_request(const CanFrame& frame);
    bool pick_next_address();
    void give_up();

    Name name_;
    std::uint8_t address_;
    FrameSink& sink_;
    State state_{State::Idle};
    std::uint32_t claim_started_ms_{0};
    std::bitset<256> taken_{};  ///< addresses claimed by other nodes with a better NAME
};

}  // namespace j1939
