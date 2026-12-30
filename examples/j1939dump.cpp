// SPDX-License-Identifier: MIT
// j1939dump: prints J1939 traffic from a SocketCAN interface, reassembling transport
// protocol messages and decoding a few well-known parameters.
//
//   usage: j1939dump <interface> [own-address]
//   e.g.   j1939dump vcan0
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>

#include "j1939/can_id.hpp"
#include "j1939/pgn.hpp"
#include "j1939/socketcan.hpp"
#include "j1939/spn.hpp"
#include "j1939/transport.hpp"

namespace {

std::uint32_t now_ms() {
    using namespace std::chrono;
    return static_cast<std::uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

class Printer final : public j1939::MessageHandler {
public:
    void on_message(const j1939::Message& m) override {
        std::printf("TP   pgn=%-6u sa=0x%02X da=0x%02X size=%u:", static_cast<unsigned>(m.pgn), m.source, m.destination,
                    static_cast<unsigned>(m.size));
        for (std::size_t i = 0; i < m.size && i < 24; ++i) {
            std::printf(" %02X", m.data[i]);
        }
        std::puts(m.size > 24 ? " ..." : "");
    }
};

void print_frame(const j1939::CanFrame& f) {
    const j1939::Id id = j1939::decode(f.id);
    std::printf("p=%u pgn=%-6u sa=0x%02X da=0x%02X [%u]", id.priority, static_cast<unsigned>(id.pgn), id.source,
                id.destination, f.dlc);
    for (std::size_t i = 0; i < f.dlc; ++i) {
        std::printf(" %02X", f.data[i]);
    }
    switch (id.pgn) {
        case j1939::pgn::kEec1:
            if (auto rpm = j1939::spn::engine_speed_rpm(f.data)) std::printf("  engine speed %.1f rpm", *rpm);
            break;
        case j1939::pgn::kCcvs:
            if (auto kmh = j1939::spn::wheel_speed_kmh(f.data)) std::printf("  vehicle speed %.2f km/h", *kmh);
            break;
        case j1939::pgn::kEt1:
            if (auto c = j1939::spn::coolant_temp_c(f.data)) std::printf("  coolant %d C", *c);
            break;
        default:
            break;
    }
    std::printf("\n");
}

class NullSink final : public j1939::FrameSink {
public:
    bool send(const j1939::CanFrame&) override { return true; }  // passive listener: never transmit
};

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <interface> [own-address]\n", argv[0]);
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 0);  // line-buffered, so output shows up immediately in pipes and files
    const auto own = static_cast<std::uint8_t>(argc > 2 ? std::strtoul(argv[2], nullptr, 0) : 0xFE);
    try {
        j1939::SocketCan bus(argv[1]);
        NullSink silent;
        Printer printer;
        j1939::TransportReceiver rx(own, silent, printer);
        for (;;) {
            if (auto frame = bus.receive(100)) {
                print_frame(*frame);
                rx.on_frame(*frame, now_ms());
            }
            rx.tick(now_ms());
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
