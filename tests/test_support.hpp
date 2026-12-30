// SPDX-License-Identifier: MIT
#pragma once

#include <vector>

#include "j1939/can_frame.hpp"
#include "j1939/transport.hpp"

namespace j1939::test {

/// Records every frame "sent" so tests can inspect the bus.
class RecordingSink final : public FrameSink {
public:
    bool send(const CanFrame& frame) override {
        frames.push_back(frame);
        return true;
    }
    std::vector<CanFrame> frames;
};

class RecordingHandler final : public MessageHandler {
public:
    void on_message(const Message& m) override { messages.push_back(m); }
    std::vector<Message> messages;
};

}  // namespace j1939::test
