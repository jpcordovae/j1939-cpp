// SPDX-License-Identifier: MIT
// Decoding of a few suspect parameter numbers (SPNs) from J1939-71, as examples of the
// scaling / "not available" conventions: 0xFE.. = error indicator, 0xFF.. = not available.
#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace j1939::spn {

using Payload = std::array<std::uint8_t, 8>;

namespace detail {
constexpr std::optional<std::uint16_t> u16_valid(const Payload& d, std::size_t lsb) noexcept {
    const auto raw = static_cast<std::uint16_t>(d[lsb] | (d[lsb + 1] << 8));
    if (raw >= 0xFE00u) {
        return std::nullopt;  // error indicator or not available
    }
    return raw;
}
constexpr std::optional<std::uint8_t> u8_valid(const Payload& d, std::size_t i) noexcept {
    if (d[i] >= 0xFEu) {
        return std::nullopt;
    }
    return d[i];
}
}  // namespace detail

/// SPN 190, engine speed (PGN 61444 EEC1, bytes 4-5): 0.125 rpm/bit.
constexpr std::optional<double> engine_speed_rpm(const Payload& eec1) noexcept {
    if (auto raw = detail::u16_valid(eec1, 3)) {
        return *raw * 0.125;
    }
    return std::nullopt;
}

/// SPN 84, wheel-based vehicle speed (PGN 65265 CCVS, bytes 2-3): 1/256 km/h per bit.
constexpr std::optional<double> wheel_speed_kmh(const Payload& ccvs) noexcept {
    if (auto raw = detail::u16_valid(ccvs, 1)) {
        return *raw / 256.0;
    }
    return std::nullopt;
}

/// SPN 110, engine coolant temperature (PGN 65262 ET1, byte 1): 1 °C/bit, offset -40 °C.
constexpr std::optional<int> coolant_temp_c(const Payload& et1) noexcept {
    if (auto raw = detail::u8_valid(et1, 0)) {
        return static_cast<int>(*raw) - 40;
    }
    return std::nullopt;
}

}  // namespace j1939::spn
