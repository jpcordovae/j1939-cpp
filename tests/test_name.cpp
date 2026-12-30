// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include "j1939/name.hpp"

using namespace j1939;

namespace {
Name sample() {
    Name n;
    n.identity_number = 0x12345;
    n.manufacturer_code = 0x2AB;
    n.ecu_instance = 5;
    n.function_instance = 17;
    n.function = 0x81;
    n.vehicle_system = 0x45;
    n.vehicle_system_instance = 9;
    n.industry_group = 2;
    n.arbitrary_address_capable = true;
    return n;
}
}  // namespace

TEST(Name, RoundTripsThroughU64) {
    const Name n = sample();
    EXPECT_EQ(Name::from_u64(n.to_u64()), n);
}

TEST(Name, RoundTripsThroughBytesLittleEndian) {
    const Name n = sample();
    const auto bytes = n.to_bytes();
    EXPECT_EQ(bytes[0], n.to_u64() & 0xFF);
    EXPECT_EQ(bytes[7] >> 7, 1);  // arbitrary-address-capable is the top bit
    EXPECT_EQ(Name::from_bytes(bytes), n);
}

TEST(Name, FieldsLandInTheRightBits) {
    Name n;
    n.industry_group = 7;
    EXPECT_EQ(n.to_u64(), 0x7ULL << 60);
    n = Name{};
    n.function = 0xFF;
    EXPECT_EQ(n.to_u64(), 0xFFULL << 40);
}

TEST(Name, LowerValueHasPriority) {
    Name a = sample();
    Name b = sample();
    b.identity_number = a.identity_number + 1;
    EXPECT_LT(a.to_u64(), b.to_u64());
}
