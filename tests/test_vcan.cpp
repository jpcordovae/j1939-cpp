// SPDX-License-Identifier: MIT
// Integration test over a Linux virtual CAN interface. Skipped unless J1939_VCAN is set:
//
//   sudo modprobe vcan && sudo ip link add vcan0 type vcan && sudo ip link set up vcan0
//   J1939_VCAN=vcan0 ctest -R Vcan
#include <gtest/gtest.h>

#include <array>
#include <cstdlib>
#include <numeric>
#include <vector>

#include "j1939/pgn.hpp"
#include "j1939/socketcan.hpp"
#include "j1939/transport.hpp"
#include "test_support.hpp"

using namespace j1939;

TEST(Vcan, BamTransferArrivesIntact) {
    const char* ifname = std::getenv("J1939_VCAN");
    if (ifname == nullptr) {
        GTEST_SKIP() << "set J1939_VCAN=<interface> to run";
    }
    SocketCan tx(ifname);
    SocketCan rx_bus(ifname);
    test::RecordingSink unused;
    test::RecordingHandler handler;
    TransportReceiver rx(0x80, unused, handler);

    std::vector<std::uint8_t> payload(100);
    std::iota(payload.begin(), payload.end(), std::uint8_t{0});
    std::array<CanFrame, 20> frames{};
    const std::size_t n = tp::make_bam(pgn::kEt1, payload, 0x21, frames);
    for (std::size_t i = 0; i < n; ++i) {
        ASSERT_TRUE(tx.send(frames[i]));
    }
    for (std::size_t i = 0; i < n; ++i) {
        auto f = rx_bus.receive(1000);
        ASSERT_TRUE(f.has_value());
        rx.on_frame(*f, static_cast<std::uint32_t>(i));
    }
    ASSERT_EQ(handler.messages.size(), 1u);
    EXPECT_TRUE(std::equal(payload.begin(), payload.end(), handler.messages[0].payload().begin()));
}
