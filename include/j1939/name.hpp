// SPDX-License-Identifier: MIT
// The 64-bit J1939 NAME (SAE J1939-81). A numerically lower NAME wins address contention.
#pragma once

#include <array>
#include <cstdint>

namespace j1939 {

struct Name {
    std::uint32_t identity_number{0};       // 21 bits
    std::uint16_t manufacturer_code{0};     // 11 bits
    std::uint8_t ecu_instance{0};           // 3 bits
    std::uint8_t function_instance{0};      // 5 bits
    std::uint8_t function{0};               // 8 bits
    std::uint8_t vehicle_system{0};         // 7 bits
    std::uint8_t vehicle_system_instance{0};// 4 bits
    std::uint8_t industry_group{0};         // 3 bits
    bool arbitrary_address_capable{false};  // 1 bit

    constexpr std::uint64_t to_u64() const noexcept {
        return (static_cast<std::uint64_t>(identity_number & 0x1FFFFFu)) |
               (static_cast<std::uint64_t>(manufacturer_code & 0x7FFu) << 21) |
               (static_cast<std::uint64_t>(ecu_instance & 0x7u) << 32) |
               (static_cast<std::uint64_t>(function_instance & 0x1Fu) << 35) |
               (static_cast<std::uint64_t>(function) << 40) |
               (static_cast<std::uint64_t>(vehicle_system & 0x7Fu) << 49) |
               (static_cast<std::uint64_t>(vehicle_system_instance & 0xFu) << 56) |
               (static_cast<std::uint64_t>(industry_group & 0x7u) << 60) |
               (static_cast<std::uint64_t>(arbitrary_address_capable ? 1u : 0u) << 63);
    }

    static constexpr Name from_u64(std::uint64_t v) noexcept {
        Name n;
        n.identity_number = static_cast<std::uint32_t>(v & 0x1FFFFFu);
        n.manufacturer_code = static_cast<std::uint16_t>((v >> 21) & 0x7FFu);
        n.ecu_instance = static_cast<std::uint8_t>((v >> 32) & 0x7u);
        n.function_instance = static_cast<std::uint8_t>((v >> 35) & 0x1Fu);
        n.function = static_cast<std::uint8_t>((v >> 40) & 0xFFu);
        n.vehicle_system = static_cast<std::uint8_t>((v >> 49) & 0x7Fu);
        n.vehicle_system_instance = static_cast<std::uint8_t>((v >> 56) & 0xFu);
        n.industry_group = static_cast<std::uint8_t>((v >> 60) & 0x7u);
        n.arbitrary_address_capable = ((v >> 63) & 0x1u) != 0;
        return n;
    }

    /// NAME as transmitted on the bus: little-endian, 8 bytes.
    constexpr std::array<std::uint8_t, 8> to_bytes() const noexcept {
        const std::uint64_t v = to_u64();
        std::array<std::uint8_t, 8> b{};
        for (std::size_t i = 0; i < 8; ++i) {
            b[i] = static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFu);
        }
        return b;
    }

    static constexpr Name from_bytes(const std::array<std::uint8_t, 8>& b) noexcept {
        std::uint64_t v = 0;
        for (std::size_t i = 0; i < 8; ++i) {
            v |= static_cast<std::uint64_t>(b[i]) << (8 * i);
        }
        return from_u64(v);
    }

    friend constexpr bool operator==(const Name& a, const Name& b) noexcept {
        return a.to_u64() == b.to_u64();
    }
};

}  // namespace j1939
