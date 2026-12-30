// SPDX-License-Identifier: MIT
#include "j1939/transport.hpp"

#include <algorithm>

#include "j1939/can_id.hpp"
#include "j1939/pgn.hpp"

namespace j1939 {

namespace {

constexpr std::uint8_t kPriorityCm = 7;

void put_pgn(CanFrame& f, std::uint32_t pgn) noexcept {
    f.data[5] = static_cast<std::uint8_t>(pgn & 0xFFu);
    f.data[6] = static_cast<std::uint8_t>((pgn >> 8) & 0xFFu);
    f.data[7] = static_cast<std::uint8_t>((pgn >> 16) & 0xFFu);
}

std::uint32_t get_pgn(const CanFrame& f) noexcept {
    return static_cast<std::uint32_t>(f.data[5]) | (static_cast<std::uint32_t>(f.data[6]) << 8) |
           (static_cast<std::uint32_t>(f.data[7]) << 16);
}

CanFrame make_cm(std::uint8_t source, std::uint8_t destination) noexcept {
    CanFrame f;
    f.id = encode(Id{.priority = kPriorityCm, .pgn = pgn::kTpConnection, .source = source, .destination = destination});
    f.dlc = 8;
    f.data.fill(0xFF);
    return f;
}

}  // namespace

std::size_t tp::make_bam(std::uint32_t pgn, std::span<const std::uint8_t> data, std::uint8_t source,
                         std::span<CanFrame> out, std::uint8_t priority) noexcept {
    const std::size_t packets = packet_count(data.size());
    if (data.size() < 9 || data.size() > kMaxSize || out.size() < packets + 1) {
        return 0;
    }
    CanFrame cm = make_cm(source, kGlobalAddress);
    cm.id = encode(Id{.priority = priority, .pgn = pgn::kTpConnection, .source = source, .destination = kGlobalAddress});
    cm.data[0] = static_cast<std::uint8_t>(Control::Bam);
    cm.data[1] = static_cast<std::uint8_t>(data.size() & 0xFFu);
    cm.data[2] = static_cast<std::uint8_t>(data.size() >> 8);
    cm.data[3] = static_cast<std::uint8_t>(packets);
    cm.data[4] = 0xFF;
    put_pgn(cm, pgn);
    out[0] = cm;

    for (std::size_t p = 0; p < packets; ++p) {
        CanFrame dt;
        dt.id = encode(Id{.priority = priority, .pgn = pgn::kTpData, .source = source, .destination = kGlobalAddress});
        dt.dlc = 8;
        dt.data.fill(0xFF);  // unused bytes of the last packet are 0xFF
        dt.data[0] = static_cast<std::uint8_t>(p + 1);
        const std::size_t offset = p * 7;
        const std::size_t n = std::min<std::size_t>(7, data.size() - offset);
        std::copy_n(data.begin() + static_cast<std::ptrdiff_t>(offset), n, dt.data.begin() + 1);
        out[p + 1] = dt;
    }
    return packets + 1;
}

TransportReceiver::TransportReceiver(std::uint8_t own_address, FrameSink& sink, MessageHandler& handler) noexcept
    : own_address_(own_address), sink_(sink), handler_(handler) {}

std::size_t TransportReceiver::active_sessions() const noexcept {
    return static_cast<std::size_t>(std::count_if(sessions_.begin(), sessions_.end(), [](const Session& s) { return s.active; }));
}

TransportReceiver::Session* TransportReceiver::find(std::uint8_t source, bool broadcast) noexcept {
    for (auto& s : sessions_) {
        if (s.active && s.source == source && s.broadcast == broadcast) {
            return &s;
        }
    }
    return nullptr;
}

TransportReceiver::Session* TransportReceiver::allocate() noexcept {
    for (auto& s : sessions_) {
        if (!s.active) {
            return &s;
        }
    }
    return nullptr;
}

void TransportReceiver::on_frame(const CanFrame& frame, std::uint32_t now_ms) {
    if (frame.dlc != 8) {
        return;
    }
    const Id id = decode(frame.id);
    const bool for_us = id.destination == kGlobalAddress || id.destination == own_address_;
    if (!for_us) {
        return;
    }
    if (id.pgn == pgn::kTpConnection) {
        on_connection_management(frame, id.source, id.destination, now_ms);
    } else if (id.pgn == pgn::kTpData) {
        on_data(frame, id.source, id.destination, now_ms);
    }
}

void TransportReceiver::on_connection_management(const CanFrame& frame, std::uint8_t source, std::uint8_t destination,
                                                 std::uint32_t now_ms) {
    const auto control = static_cast<tp::Control>(frame.data[0]);
    const std::uint16_t size = static_cast<std::uint16_t>(frame.data[1] | (frame.data[2] << 8));
    const std::uint8_t packets = frame.data[3];
    const std::uint32_t pgn = get_pgn(frame);
    const bool broadcast = destination == kGlobalAddress;

    switch (control) {
        case tp::Control::Bam:
        case tp::Control::Rts: {
            const bool is_bam = control == tp::Control::Bam;
            if (is_bam != broadcast) {
                return;  // BAM must be broadcast, RTS must be directed
            }
            if (size < 9 || size > tp::kMaxSize || packets != tp::packet_count(size)) {
                if (!is_bam) {
                    send_abort(source, pgn, tp::AbortReason::NoResources);
                }
                return;
            }
            Session* s = find(source, broadcast);
            if (s == nullptr) {
                s = allocate();
            }
            // A new announcement from the same source replaces the old transfer (J1939-21).
            if (s == nullptr) {
                if (!is_bam) {
                    send_abort(source, pgn, tp::AbortReason::NoResources);
                }
                return;
            }
            *s = Session{};
            s->active = true;
            s->broadcast = is_bam;
            s->source = source;
            s->pgn = pgn;
            s->size = size;
            s->total_packets = packets;
            s->max_per_cts = is_bam ? 0xFF : frame.data[4];
            s->last_ms = now_ms;
            s->message.pgn = pgn;
            s->message.source = source;
            s->message.destination = destination;
            s->message.size = size;
            if (!is_bam) {
                send_cts(*s);
            }
            break;
        }
        case tp::Control::Abort:
            if (Session* s = find(source, false); s != nullptr && s->pgn == pgn) {
                s->active = false;
            }
            break;
        default:
            break;  // CTS / EndOfMsgAck are for senders
    }
}

void TransportReceiver::on_data(const CanFrame& frame, std::uint8_t source, std::uint8_t destination, std::uint32_t now_ms) {
    const bool broadcast = destination == kGlobalAddress;
    Session* s = find(source, broadcast);
    if (s == nullptr) {
        return;
    }
    const std::uint8_t seq = frame.data[0];
    if (seq != s->next_seq || (!s->broadcast && seq > s->window_end)) {
        if (!s->broadcast) {
            send_abort(source, s->pgn, tp::AbortReason::BadSequence);
        }
        s->active = false;
        return;
    }
    const std::size_t offset = static_cast<std::size_t>(seq - 1) * 7;
    const std::size_t n = std::min<std::size_t>(7, s->size - offset);
    std::copy_n(frame.data.begin() + 1, n, s->message.data.begin() + static_cast<std::ptrdiff_t>(offset));
    s->last_ms = now_ms;
    ++s->next_seq;

    if (seq == s->total_packets) {
        complete(*s);
    } else if (!s->broadcast && seq == s->window_end) {
        send_cts(*s);
    }
}

void TransportReceiver::send_cts(Session& s) {
    const unsigned remaining = s.total_packets - s.next_seq + 1u;
    const unsigned window = std::min<unsigned>(remaining, s.max_per_cts);
    s.window_end = static_cast<std::uint8_t>(s.next_seq + window - 1);
    CanFrame f = make_cm(own_address_, s.source);
    f.data[0] = static_cast<std::uint8_t>(tp::Control::Cts);
    f.data[1] = static_cast<std::uint8_t>(window);
    f.data[2] = s.next_seq;
    put_pgn(f, s.pgn);
    sink_.send(f);
}

void TransportReceiver::send_end_of_msg_ack(const Session& s) {
    CanFrame f = make_cm(own_address_, s.source);
    f.data[0] = static_cast<std::uint8_t>(tp::Control::EndOfMsgAck);
    f.data[1] = static_cast<std::uint8_t>(s.size & 0xFFu);
    f.data[2] = static_cast<std::uint8_t>(s.size >> 8);
    f.data[3] = s.total_packets;
    put_pgn(f, s.pgn);
    sink_.send(f);
}

void TransportReceiver::send_abort(std::uint8_t to, std::uint32_t pgn, tp::AbortReason reason) {
    CanFrame f = make_cm(own_address_, to);
    f.data[0] = static_cast<std::uint8_t>(tp::Control::Abort);
    f.data[1] = static_cast<std::uint8_t>(reason);
    put_pgn(f, pgn);
    sink_.send(f);
}

void TransportReceiver::complete(Session& s) {
    if (!s.broadcast) {
        send_end_of_msg_ack(s);
    }
    s.active = false;
    handler_.on_message(s.message);
}

void TransportReceiver::tick(std::uint32_t now_ms) {
    for (auto& s : sessions_) {
        if (s.active && now_ms - s.last_ms > kT1Ms) {
            if (!s.broadcast) {
                send_abort(s.source, s.pgn, tp::AbortReason::Timeout);
            }
            s.active = false;
        }
    }
}

}  // namespace j1939
