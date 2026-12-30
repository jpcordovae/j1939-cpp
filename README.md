# j1939-cpp

[![CI](https://github.com/jpcordovae/j1939-cpp/actions/workflows/ci.yml/badge.svg)](https://github.com/jpcordovae/j1939-cpp/actions/workflows/ci.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)
![License: MIT](https://img.shields.io/badge/license-MIT-green)

A small, **heap-free C++20 implementation of SAE J1939**, the CAN-based protocol used in trucks, buses,
agricultural and construction machinery. It is written for embedded targets first (no exceptions or dynamic
allocation in the core) and ships with a Linux SocketCAN backend and a `j1939dump` tool for real or virtual buses.

## Features

| Area | What's implemented | Spec |
|---|---|---|
| Identifiers | 29-bit CAN ID ⇄ priority / PGN / source / destination, PDU1 vs PDU2, data-page bits (`constexpr`) | J1939-21 |
| NAME | 64-bit NAME encode/decode, wire byte order, contention ordering | J1939-81 |
| Address claim | Claim, defend, 250 ms window, *Cannot Claim*, self-configurable address selection (128–247), Request for Address Claimed | J1939-81 |
| Transport protocol | BAM sender + receiver, RTS/CTS receiver with CTS windowing, End-of-Message ACK, Abort (timeout, sequence, resources), up to 1785 bytes, 4 concurrent sessions in fixed storage | J1939-21 |
| Parameters | SPN decoding examples with the J1939 *error / not available* conventions: engine speed (SPN 190), wheel speed (SPN 84), coolant temperature (SPN 110) | J1939-71 |
| Backend | Linux SocketCAN raw socket (`can0`, `vcan0`, …) | – |

## Architecture

```mermaid
flowchart LR
    subgraph core["libj1939 (portable, no heap)"]
        ID[can_id<br/>encode / decode]
        AC[AddressClaimer<br/>state machine]
        TP[TransportReceiver<br/>BAM + RTS/CTS]
        SPN[spn<br/>parameter decoding]
    end
    BUS[(CAN bus)] <--> SC[SocketCan<br/>FrameSink]
    SC -- frames --> AC
    SC -- frames --> TP
    AC -- FrameSink --> SC
    TP -- FrameSink --> SC
    TP -- MessageHandler --> APP[Application]
```

The protocol logic never touches the OS. It receives frames through `on_frame()`, gets time through `tick(now_ms)`,
and transmits through a `FrameSink` interface. That makes every state machine fully testable on a PC
(see `tests/`) and portable to an RTOS or bare-metal target by implementing one `send()` function.

## Quick start

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Listen to a virtual bus:

```bash
sudo modprobe vcan
sudo ip link add vcan0 type vcan && sudo ip link set up vcan0
./build/j1939dump vcan0
# in another terminal (can-utils): engine speed 1500 rpm from SA 0x00
cansend vcan0 0CF00400#FFFFFFE02EFFFFFF
```

```
p=3 pgn=61444  sa=0x00 da=0xFF [8] FF FF FF E0 2E FF FF FF  engine speed 1500.0 rpm
```

### Using the library

```cpp
#include "j1939/address_claim.hpp"
#include "j1939/socketcan.hpp"

j1939::SocketCan bus("can0");
j1939::Name name;
name.identity_number = 0x1234;
name.manufacturer_code = 0x7FF;          // reserved for experimental use
name.arbitrary_address_capable = true;

j1939::AddressClaimer claimer(name, 0x80, bus);
claimer.start(now_ms());
while (claimer.state() != j1939::AddressClaimer::State::Claimed) {
    if (auto f = bus.receive(10)) claimer.on_frame(*f, now_ms());
    claimer.tick(now_ms());
}
```

## Design decisions

- **No dynamic allocation in the core.** Sessions and reassembly buffers live in fixed arrays sized at compile time
  (`TransportReceiver::kMaxSessions`), so memory use is known up front, which matters on microcontrollers.
- **Time is injected** (`now_ms`) rather than read from a clock, so timeouts are deterministic in tests.
- **Strict compiler settings:** `-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror` on the library; CI also runs
  AddressSanitizer and UndefinedBehaviorSanitizer and an integration test over `vcan`.

## Testing

- 29 unit tests (GoogleTest) cover identifier coding, NAME layout, address contention scenarios, BAM and RTS/CTS
  round trips (including a maximum-size 1785-byte transfer), sequencing errors, timeouts and session exhaustion.
- An integration test sends a BAM transfer through a real Linux `vcan` interface (`J1939_VCAN=vcan0`).

## Roadmap

- RTS/CTS **sender** and extended transport protocol (ETP, > 1785 bytes)
- Diagnostic messages (DM1 active faults) decoding
- Zephyr / FreeRTOS `FrameSink` examples for STM32 and ESP32 (TWAI)

## License

MIT. This is an independent implementation based on publicly available descriptions of the J1939 standard;
it is not affiliated with SAE International.
