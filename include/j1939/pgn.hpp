// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>

namespace j1939::pgn {

// Network management and transport (J1939-21 / J1939-81)
inline constexpr std::uint32_t kRequest = 59904;          // 0xEA00
inline constexpr std::uint32_t kAddressClaimed = 60928;   // 0xEE00
inline constexpr std::uint32_t kTpConnection = 60416;     // 0xEC00 (TP.CM)
inline constexpr std::uint32_t kTpData = 60160;           // 0xEB00 (TP.DT)
inline constexpr std::uint32_t kAcknowledgment = 59392;   // 0xE800

// A few common application PGNs (J1939-71)
inline constexpr std::uint32_t kEec1 = 61444;  // 0xF004 Electronic Engine Controller 1
inline constexpr std::uint32_t kCcvs = 65265;  // 0xFEF1 Cruise Control / Vehicle Speed
inline constexpr std::uint32_t kEt1 = 65262;   // 0xFEEE Engine Temperature 1

}  // namespace j1939::pgn
