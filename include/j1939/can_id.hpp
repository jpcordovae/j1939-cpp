// SPDX-License-Identifier: MIT
// J1939 29-bit identifier layout (SAE J1939-21):
//
//   28..26  priority (3 bits)
//   25      extended data page (EDP)
//   24      data page (DP)
//   23..16  PDU format (PF)
//   15..8   PDU specific (PS): destination address if PF < 240, group extension otherwise
//   7..0    source address (SA)
//
// The 18-bit parameter group number (PGN) is EDP|DP|PF|PS, with PS forced to zero for
// PDU1 (destination-specific) groups.
#pragma once

#include <cstdint>

namespace j1939 {

inline constexpr std::uint8_t kGlobalAddress = 0xFF;  ///< broadcast destination
inline constexpr std::uint8_t kNullAddress = 0xFE;    ///< "no address" (used by Cannot Claim)

struct Id {
    std::uint8_t priority{6};
    std::uint32_t pgn{0};
    std::uint8_t source{kNullAddress};
    std::uint8_t destination{kGlobalAddress};  ///< only meaningful for PDU1 PGNs

    friend constexpr bool operator==(const Id&, const Id&) = default;
};

constexpr std::uint8_t pdu_format(std::uint32_t pgn) noexcept {
    return static_cast<std::uint8_t>((pgn >> 8) & 0xFFu);
}

/// PDU1 groups (PF < 240) are addressed to a destination; PDU2 groups are broadcast.
constexpr bool is_pdu1(std::uint32_t pgn) noexcept { return pdu_format(pgn) < 240u; }

/// Builds the 29-bit CAN identifier for a J1939 message.
constexpr std::uint32_t encode(const Id& id) noexcept {
    std::uint32_t pgn = id.pgn & 0x3FFFFu;
    if (is_pdu1(pgn)) {
        pgn = (pgn & 0x3FF00u) | id.destination;
    }
    return (static_cast<std::uint32_t>(id.priority & 0x7u) << 26) | (pgn << 8) | id.source;
}

/// Splits a 29-bit CAN identifier into its J1939 fields.
constexpr Id decode(std::uint32_t can_id) noexcept {
    can_id &= 0x1FFFFFFFu;
    Id id;
    id.priority = static_cast<std::uint8_t>((can_id >> 26) & 0x7u);
    std::uint32_t pgn = (can_id >> 8) & 0x3FFFFu;
    id.source = static_cast<std::uint8_t>(can_id & 0xFFu);
    if (is_pdu1(pgn)) {
        id.destination = static_cast<std::uint8_t>(pgn & 0xFFu);
        pgn &= 0x3FF00u;
    } else {
        id.destination = kGlobalAddress;
    }
    id.pgn = pgn;
    return id;
}

}  // namespace j1939
