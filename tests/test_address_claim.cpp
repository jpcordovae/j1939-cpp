// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include "j1939/address_claim.hpp"
#include "j1939/can_id.hpp"
#include "j1939/pgn.hpp"
#include "test_support.hpp"

using namespace j1939;
using test::RecordingSink;

namespace {

Name make_name(std::uint32_t identity, bool arbitrary) {
    Name n;
    n.identity_number = identity;
    n.manufacturer_code = 0x123;
    n.function = 0x81;
    n.industry_group = 2;
    n.arbitrary_address_capable = arbitrary;
    return n;
}

CanFrame request_for_address_claim(std::uint8_t to) {
    CanFrame f;
    f.id = encode(Id{.priority = 6, .pgn = pgn::kRequest, .source = 0xF9, .destination = to});
    f.dlc = 3;
    f.data[0] = 0x00;
    f.data[1] = 0xEE;
    f.data[2] = 0x00;
    return f;
}

std::uint8_t source_of(const CanFrame& f) { return decode(f.id).source; }

}  // namespace

TEST(AddressClaim, ClaimsPreferredAddressAfterTimeout) {
    RecordingSink bus;
    AddressClaimer ac(make_name(100, false), 0x80, bus);
    ac.start(0);
    ASSERT_EQ(bus.frames.size(), 1u);
    EXPECT_EQ(decode(bus.frames[0].id).pgn, pgn::kAddressClaimed);
    EXPECT_EQ(source_of(bus.frames[0]), 0x80);
    EXPECT_EQ(Name::from_bytes(bus.frames[0].data), ac.name());

    ac.tick(249);
    EXPECT_EQ(ac.state(), AddressClaimer::State::Claiming);
    ac.tick(250);
    EXPECT_EQ(ac.state(), AddressClaimer::State::Claimed);
    EXPECT_EQ(ac.address(), 0x80);
}

TEST(AddressClaim, DefendsAddressAgainstLowerPriorityName) {
    RecordingSink bus;
    AddressClaimer ac(make_name(100, false), 0x80, bus);
    ac.start(0);
    ac.on_frame(AddressClaimer::make_claim(make_name(200, false), 0x80), 10);  // worse NAME
    ASSERT_EQ(bus.frames.size(), 2u);
    EXPECT_EQ(source_of(bus.frames[1]), 0x80);  // re-claim
    ac.tick(300);
    EXPECT_EQ(ac.state(), AddressClaimer::State::Claimed);
}

TEST(AddressClaim, ArbitraryCapableMovesToNextFreeAddress) {
    RecordingSink bus;
    AddressClaimer ac(make_name(200, true), 0x80, bus);
    ac.start(0);
    ac.on_frame(AddressClaimer::make_claim(make_name(100, false), 0x80), 10);  // better NAME takes 0x80
    ASSERT_EQ(bus.frames.size(), 2u);
    EXPECT_EQ(source_of(bus.frames[1]), 0x81);
    EXPECT_EQ(ac.state(), AddressClaimer::State::Claiming);
    ac.tick(260);  // window restarts at the new claim (t=10)
    EXPECT_EQ(ac.state(), AddressClaimer::State::Claimed);
    EXPECT_EQ(ac.address(), 0x81);
}

TEST(AddressClaim, NonArbitraryNodeGivesUp) {
    RecordingSink bus;
    AddressClaimer ac(make_name(200, false), 0x80, bus);
    ac.start(0);
    ac.on_frame(AddressClaimer::make_claim(make_name(100, false), 0x80), 10);
    EXPECT_EQ(ac.state(), AddressClaimer::State::CannotClaim);
    EXPECT_EQ(ac.address(), kNullAddress);
    EXPECT_EQ(source_of(bus.frames.back()), kNullAddress);  // "Cannot Claim Address"
}

TEST(AddressClaim, SkipsAddressesTakenByBetterNames) {
    RecordingSink bus;
    AddressClaimer ac(make_name(500, true), 0x80, bus);
    ac.on_frame(AddressClaimer::make_claim(make_name(1, false), 0x81), 0);  // 0x81 seen before we start
    ac.start(0);
    ac.on_frame(AddressClaimer::make_claim(make_name(2, false), 0x80), 5);
    EXPECT_EQ(ac.address(), 0x82);
}

TEST(AddressClaim, AnswersRequestForAddressClaimed) {
    RecordingSink bus;
    AddressClaimer ac(make_name(100, false), 0x80, bus);
    ac.start(0);
    ac.tick(300);
    ac.on_frame(request_for_address_claim(kGlobalAddress), 400);
    ac.on_frame(request_for_address_claim(0x80), 410);
    ac.on_frame(request_for_address_claim(0x33), 420);  // not for us
    ASSERT_EQ(bus.frames.size(), 3u);
    EXPECT_EQ(source_of(bus.frames[1]), 0x80);
    EXPECT_EQ(source_of(bus.frames[2]), 0x80);
}

TEST(AddressClaim, LaterContentionAfterClaimedIsStillHandled) {
    RecordingSink bus;
    AddressClaimer ac(make_name(300, true), 0x80, bus);
    ac.start(0);
    ac.tick(300);
    ASSERT_EQ(ac.state(), AddressClaimer::State::Claimed);
    ac.on_frame(AddressClaimer::make_claim(make_name(5, false), 0x80), 1000);  // newcomer with better NAME
    EXPECT_EQ(ac.state(), AddressClaimer::State::Claiming);
    EXPECT_NE(ac.address(), 0x80);
}
