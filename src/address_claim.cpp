// SPDX-License-Identifier: MIT
#include "j1939/address_claim.hpp"

#include "j1939/can_id.hpp"
#include "j1939/pgn.hpp"

namespace j1939 {

AddressClaimer::AddressClaimer(const Name& name, std::uint8_t preferred_address, FrameSink& sink) noexcept
    : name_(name), address_(preferred_address), sink_(sink) {}

CanFrame AddressClaimer::make_claim(const Name& name, std::uint8_t source) noexcept {
    CanFrame f;
    f.id = encode(Id{.priority = 6, .pgn = pgn::kAddressClaimed, .source = source, .destination = kGlobalAddress});
    f.dlc = 8;
    f.data = name.to_bytes();
    return f;
}

void AddressClaimer::start(std::uint32_t now_ms) { claim(address_, now_ms); }

void AddressClaimer::claim(std::uint8_t address, std::uint32_t now_ms) {
    address_ = address;
    state_ = State::Claiming;
    claim_started_ms_ = now_ms;
    sink_.send(make_claim(name_, address_));
}

void AddressClaimer::tick(std::uint32_t now_ms) {
    if (state_ == State::Claiming && now_ms - claim_started_ms_ >= kClaimTimeoutMs) {
        state_ = State::Claimed;
    }
}

void AddressClaimer::on_frame(const CanFrame& frame, std::uint32_t now_ms) {
    const Id id = decode(frame.id);
    if (id.pgn == pgn::kAddressClaimed && frame.dlc == 8) {
        const std::uint64_t their_name = Name::from_bytes(frame.data).to_u64();
        if (their_name != name_.to_u64()) {
            handle_competing_claim(id.source, their_name, now_ms);
        }
    } else if (id.pgn == pgn::kRequest && frame.dlc >= 3) {
        if (id.destination == kGlobalAddress || id.destination == address_) {
            handle_request(frame);
        }
    }
}

void AddressClaimer::handle_request(const CanFrame& frame) {
    const std::uint32_t requested = static_cast<std::uint32_t>(frame.data[0]) |
                                    (static_cast<std::uint32_t>(frame.data[1]) << 8) |
                                    (static_cast<std::uint32_t>(frame.data[2]) << 16);
    if (requested != pgn::kAddressClaimed) {
        return;
    }
    switch (state_) {
        case State::Claiming:
        case State::Claimed:
            sink_.send(make_claim(name_, address_));
            break;
        case State::CannotClaim:
            sink_.send(make_claim(name_, kNullAddress));
            break;
        case State::Idle:
            break;
    }
}

void AddressClaimer::handle_competing_claim(std::uint8_t their_address, std::uint64_t their_name, std::uint32_t now_ms) {
    if (their_address == kNullAddress) {
        return;  // a "cannot claim" message never competes
    }
    const bool they_win = their_name < name_.to_u64();
    if (they_win) {
        taken_.set(their_address);
    }
    if (their_address != address_ || state_ == State::Idle || state_ == State::CannotClaim) {
        return;
    }
    if (!they_win) {
        // We have priority: defend the address by re-sending our claim.
        sink_.send(make_claim(name_, address_));
        return;
    }
    if (name_.arbitrary_address_capable && pick_next_address()) {
        claim(address_, now_ms);
    } else {
        give_up();
    }
}

bool AddressClaimer::pick_next_address() {
    for (unsigned a = kDynamicFirst; a <= kDynamicLast; ++a) {
        if (!taken_.test(a) && a != address_) {
            address_ = static_cast<std::uint8_t>(a);
            return true;
        }
    }
    return false;
}

void AddressClaimer::give_up() {
    state_ = State::CannotClaim;
    address_ = kNullAddress;
    sink_.send(make_claim(name_, kNullAddress));
}

}  // namespace j1939
