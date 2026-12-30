// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include <numeric>
#include <vector>

#include "j1939/can_id.hpp"
#include "j1939/pgn.hpp"
#include "j1939/transport.hpp"
#include "test_support.hpp"

using namespace j1939;
using test::RecordingHandler;
using test::RecordingSink;

namespace {

std::vector<std::uint8_t> pattern(std::size_t n) {
    std::vector<std::uint8_t> v(n);
    std::iota(v.begin(), v.end(), std::uint8_t{1});
    return v;
}

CanFrame rts(std::uint8_t from, std::uint8_t to, std::uint16_t size, std::uint32_t pgn, std::uint8_t max_per_cts = 0xFF) {
    CanFrame f;
    f.id = encode(Id{.priority = 7, .pgn = pgn::kTpConnection, .source = from, .destination = to});
    f.dlc = 8;
    f.data = {16, static_cast<std::uint8_t>(size & 0xFF), static_cast<std::uint8_t>(size >> 8),
              static_cast<std::uint8_t>(tp::packet_count(size)), max_per_cts,
              static_cast<std::uint8_t>(pgn & 0xFF), static_cast<std::uint8_t>((pgn >> 8) & 0xFF),
              static_cast<std::uint8_t>(pgn >> 16)};
    return f;
}

CanFrame dt(std::uint8_t from, std::uint8_t to, std::uint8_t seq, const std::vector<std::uint8_t>& payload) {
    CanFrame f;
    f.id = encode(Id{.priority = 7, .pgn = pgn::kTpData, .source = from, .destination = to});
    f.dlc = 8;
    f.data.fill(0xFF);
    f.data[0] = seq;
    const std::size_t offset = (seq - 1u) * 7u;
    for (std::size_t i = 0; i < 7 && offset + i < payload.size(); ++i) {
        f.data[i + 1] = payload[offset + i];
    }
    return f;
}

std::uint8_t control_of(const CanFrame& f) { return f.data[0]; }

}  // namespace

TEST(Bam, BuildsAnnouncementAndPaddedDataPackets) {
    const auto payload = pattern(20);  // 3 packets
    std::array<CanFrame, 8> out{};
    const std::size_t n = tp::make_bam(pgn::kEt1, payload, 0x21, out);
    ASSERT_EQ(n, 4u);
    EXPECT_EQ(decode(out[0].id).pgn, pgn::kTpConnection);
    EXPECT_EQ(decode(out[0].id).destination, kGlobalAddress);
    EXPECT_EQ(control_of(out[0]), static_cast<std::uint8_t>(tp::Control::Bam));
    EXPECT_EQ(out[0].data[1], 20);
    EXPECT_EQ(out[0].data[3], 3);
    EXPECT_EQ(out[3].data[0], 3);     // sequence number
    EXPECT_EQ(out[3].data[6], 20);    // last payload byte
    EXPECT_EQ(out[3].data[7], 0xFF);  // padding
}

TEST(Bam, RejectsShortOrOversizedMessages) {
    std::array<CanFrame, 300> out{};
    EXPECT_EQ(tp::make_bam(pgn::kEt1, pattern(8), 0x21, out), 0u);
    EXPECT_EQ(tp::make_bam(pgn::kEt1, pattern(1786), 0x21, out), 0u);
    std::array<CanFrame, 2> too_small{};
    EXPECT_EQ(tp::make_bam(pgn::kEt1, pattern(20), 0x21, too_small), 0u);
}

TEST(Bam, SenderAndReceiverRoundTripMaximumSize) {
    RecordingSink bus;
    RecordingHandler handler;
    TransportReceiver rx(0x80, bus, handler);
    const auto payload = pattern(tp::kMaxSize);
    std::array<CanFrame, 256> frames{};
    const std::size_t n = tp::make_bam(65000, payload, 0x21, frames);
    ASSERT_EQ(n, 256u);
    for (std::size_t i = 0; i < n; ++i) {
        rx.on_frame(frames[i], static_cast<std::uint32_t>(i * 50));
    }
    ASSERT_EQ(handler.messages.size(), 1u);
    const Message& m = handler.messages[0];
    EXPECT_EQ(m.pgn, 65000u);
    EXPECT_EQ(m.source, 0x21);
    ASSERT_EQ(m.size, tp::kMaxSize);
    EXPECT_TRUE(std::equal(payload.begin(), payload.end(), m.payload().begin()));
    EXPECT_TRUE(bus.frames.empty());  // BAM never answers
    EXPECT_EQ(rx.active_sessions(), 0u);
}

TEST(Bam, OutOfOrderPacketDropsSession) {
    RecordingSink bus;
    RecordingHandler handler;
    TransportReceiver rx(0x80, bus, handler);
    std::array<CanFrame, 8> frames{};
    tp::make_bam(pgn::kEt1, pattern(20), 0x21, frames);
    rx.on_frame(frames[0], 0);
    rx.on_frame(frames[2], 10);  // skipped packet 1
    EXPECT_EQ(rx.active_sessions(), 0u);
    EXPECT_TRUE(handler.messages.empty());
}

TEST(Bam, TimesOutAfterT1) {
    RecordingSink bus;
    RecordingHandler handler;
    TransportReceiver rx(0x80, bus, handler);
    std::array<CanFrame, 8> frames{};
    tp::make_bam(pgn::kEt1, pattern(20), 0x21, frames);
    rx.on_frame(frames[0], 0);
    rx.on_frame(frames[1], 10);
    rx.tick(10 + TransportReceiver::kT1Ms + 1);
    EXPECT_EQ(rx.active_sessions(), 0u);
}

TEST(RtsCts, FullHandshakeWithWindowing) {
    RecordingSink bus;
    RecordingHandler handler;
    TransportReceiver rx(0x80, bus, handler);
    const auto payload = pattern(30);  // 5 packets
    rx.on_frame(rts(0x21, 0x80, 30, 65100, /*max_per_cts=*/2), 0);

    ASSERT_EQ(bus.frames.size(), 1u);
    EXPECT_EQ(control_of(bus.frames[0]), static_cast<std::uint8_t>(tp::Control::Cts));
    EXPECT_EQ(decode(bus.frames[0].id).destination, 0x21);
    EXPECT_EQ(bus.frames[0].data[1], 2);  // window size
    EXPECT_EQ(bus.frames[0].data[2], 1);  // next packet

    rx.on_frame(dt(0x21, 0x80, 1, payload), 10);
    rx.on_frame(dt(0x21, 0x80, 2, payload), 20);
    ASSERT_EQ(bus.frames.size(), 2u);
    EXPECT_EQ(bus.frames[1].data[2], 3);  // second CTS asks from packet 3

    rx.on_frame(dt(0x21, 0x80, 3, payload), 30);
    rx.on_frame(dt(0x21, 0x80, 4, payload), 40);
    rx.on_frame(dt(0x21, 0x80, 5, payload), 50);  // window for the last CTS is a single packet

    ASSERT_EQ(handler.messages.size(), 1u);
    EXPECT_TRUE(std::equal(payload.begin(), payload.end(), handler.messages[0].payload().begin()));
    EXPECT_EQ(control_of(bus.frames.back()), static_cast<std::uint8_t>(tp::Control::EndOfMsgAck));
    EXPECT_EQ(bus.frames.back().data[1], 30);
}

TEST(RtsCts, IgnoresTransfersForOtherNodes) {
    RecordingSink bus;
    RecordingHandler handler;
    TransportReceiver rx(0x80, bus, handler);
    rx.on_frame(rts(0x21, 0x55, 30, 65100), 0);
    EXPECT_TRUE(bus.frames.empty());
    EXPECT_EQ(rx.active_sessions(), 0u);
}

TEST(RtsCts, BadSequenceSendsAbort) {
    RecordingSink bus;
    RecordingHandler handler;
    TransportReceiver rx(0x80, bus, handler);
    const auto payload = pattern(30);
    rx.on_frame(rts(0x21, 0x80, 30, 65100), 0);
    rx.on_frame(dt(0x21, 0x80, 2, payload), 10);
    EXPECT_EQ(control_of(bus.frames.back()), static_cast<std::uint8_t>(tp::Control::Abort));
    EXPECT_EQ(bus.frames.back().data[1], static_cast<std::uint8_t>(tp::AbortReason::BadSequence));
    EXPECT_EQ(rx.active_sessions(), 0u);
}

TEST(RtsCts, TimeoutSendsAbort) {
    RecordingSink bus;
    RecordingHandler handler;
    TransportReceiver rx(0x80, bus, handler);
    rx.on_frame(rts(0x21, 0x80, 30, 65100), 0);
    rx.tick(TransportReceiver::kT1Ms + 1);
    EXPECT_EQ(control_of(bus.frames.back()), static_cast<std::uint8_t>(tp::Control::Abort));
    EXPECT_EQ(bus.frames.back().data[1], static_cast<std::uint8_t>(tp::AbortReason::Timeout));
}

TEST(RtsCts, RunsOutOfSessionsGracefully) {
    RecordingSink bus;
    RecordingHandler handler;
    TransportReceiver rx(0x80, bus, handler);
    for (std::uint8_t sa = 0x10; sa < 0x10 + TransportReceiver::kMaxSessions; ++sa) {
        rx.on_frame(rts(sa, 0x80, 30, 65100), 0);
    }
    EXPECT_EQ(rx.active_sessions(), TransportReceiver::kMaxSessions);
    rx.on_frame(rts(0x40, 0x80, 30, 65100), 0);
    EXPECT_EQ(control_of(bus.frames.back()), static_cast<std::uint8_t>(tp::Control::Abort));
    EXPECT_EQ(bus.frames.back().data[1], static_cast<std::uint8_t>(tp::AbortReason::NoResources));
}
