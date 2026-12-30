// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include "j1939/spn.hpp"

using namespace j1939::spn;

TEST(Spn, EngineSpeed) {
    // 1500 rpm = 12000 counts of 0.125 rpm = 0x2EE0 at bytes 4-5
    const Payload eec1{0xFF, 0xFF, 0xFF, 0xE0, 0x2E, 0xFF, 0xFF, 0xFF};
    ASSERT_TRUE(engine_speed_rpm(eec1).has_value());
    EXPECT_DOUBLE_EQ(*engine_speed_rpm(eec1), 1500.0);
}

TEST(Spn, NotAvailableAndErrorAreRejected) {
    const Payload not_available{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    const Payload error{0xFF, 0xFF, 0xFF, 0x00, 0xFE, 0xFF, 0xFF, 0xFF};
    EXPECT_FALSE(engine_speed_rpm(not_available).has_value());
    EXPECT_FALSE(engine_speed_rpm(error).has_value());
}

TEST(Spn, WheelSpeedAndCoolant) {
    const Payload ccvs{0xFF, 0x00, 0x50, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};  // 0x5000/256 = 80 km/h
    EXPECT_DOUBLE_EQ(*wheel_speed_kmh(ccvs), 80.0);
    const Payload et1{130, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};  // 130 - 40 = 90 C
    EXPECT_EQ(*coolant_temp_c(et1), 90);
}
