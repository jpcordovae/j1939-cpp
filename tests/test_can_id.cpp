// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include "j1939/can_id.hpp"
#include "j1939/pgn.hpp"

using namespace j1939;

TEST(CanId, DecodesPdu2Broadcast) {
    // EEC1 from engine (SA 0x00), priority 3: 0x0CF00400
    const Id id = decode(0x0CF00400u);
    EXPECT_EQ(id.priority, 3);
    EXPECT_EQ(id.pgn, pgn::kEec1);
    EXPECT_EQ(id.source, 0x00);
    EXPECT_EQ(id.destination, kGlobalAddress);
}

TEST(CanId, DecodesPdu1Destination) {
    // Request (0xEA00) from SA 0xF9 to DA 0x00, priority 6: 0x18EA00F9
    const Id id = decode(0x18EA00F9u);
    EXPECT_EQ(id.priority, 6);
    EXPECT_EQ(id.pgn, pgn::kRequest);
    EXPECT_EQ(id.source, 0xF9);
    EXPECT_EQ(id.destination, 0x00);
}

TEST(CanId, EncodeIsInverseOfDecode) {
    for (std::uint32_t raw : {0x0CF00400u, 0x18EA00F9u, 0x18EEFF80u, 0x1CECFF21u, 0x1CEBFF21u, 0x18FEF100u}) {
        EXPECT_EQ(encode(decode(raw)), raw) << std::hex << raw;
    }
}

TEST(CanId, Pdu2IgnoresDestinationWhenEncoding) {
    const Id id{.priority = 6, .pgn = pgn::kCcvs, .source = 0x17, .destination = 0x42};
    EXPECT_EQ(encode(id), 0x18FEF117u);
}

TEST(CanId, DataPageBitsArePartOfPgn) {
    const Id id{.priority = 6, .pgn = 0x1FF00, .source = 0x01};  // DP=1, PF=0xFF
    EXPECT_EQ(decode(encode(id)).pgn, 0x1FF00u);
    static_assert(is_pdu1(pgn::kRequest) && !is_pdu1(pgn::kEec1));
}
