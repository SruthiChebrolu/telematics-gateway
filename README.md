# Telematics Gateway

![CI](https://github.com/SruthiChebrolu/telematics-gateway/actions/workflows/ci.yml/badge.svg)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Linux](https://img.shields.io/badge/platform-Linux-FCC624)

A Linux UDP gateway in modern C++ that receives binary telemetry frames from vehicle units over Ethernet, validates them, detects lost and repeated packets, and writes clean JSON for downstream systems. It ships with a simulator that sends realistic frames, including deliberate packet loss.

## Why it's built this way

Telematics units usually send small binary packets over UDP: they're cheap on bandwidth, but UDP can drop, duplicate or reorder packets, and bits can flip on noisy links. The gateway handles each of these cases:

| Problem | How the gateway handles it |
|---|---|
| Corrupted bytes | CRC-16/CCITT over the frame; a mismatch is rejected |
| Wrong or foreign packets | Magic bytes `TG` and a protocol version check |
| Physically impossible values | Range checks: fuel up to 100%, speed up to 400 km/h, rpm up to 12,000 |
| Lost packets | Per-vehicle sequence tracking counts gaps |
| Duplicates and reordering | Detected and dropped, so each frame is output once |
| 32-bit sequence wraparound | Handled with unsigned arithmetic |

## Frame format

24 bytes, little-endian:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | magic `0x54 0x47` ("TG") |
| 2 | 1 | version (1) |
| 3 | 1 | flags: bit 0 ignition, bit 1 fault |
| 4 | 4 | vehicle id |
| 8 | 4 | sequence number |
| 12 | 4 | timestamp (Unix seconds) |
| 16 | 2 | speed (km/h × 10) |
| 18 | 2 | rpm |
| 20 | 1 | fuel % |
| 21 | 1 | coolant °C + 40 |
| 22 | 2 | CRC-16/CCITT-FALSE of bytes 0 to 21 |

## Build and run

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure

# Terminal 1: start the gateway
./build/telematics-gateway 5600

# Terminal 2: send 30 frames, dropping every 10th
./build/telematics-sim 127.0.0.1 5600 30 10
```

Output, one JSON line per accepted frame:

```json
{"vehicle_id":4021,"seq":1,"ts":1765000001,"speed_kmh":41.0,"rpm":1550,"fuel_pct":80,"coolant_c":70,"ignition":true,"fault":false}
```

When it stops (Ctrl+C or SIGTERM), the gateway prints its stats:

```
accepted=27 rejected=0 dropped=2 duplicates=0 out_of_order=0
```

## Quality

- Compiled with `-Wall -Wextra -Wpedantic -Werror`.
- CI builds with both GCC and Clang, with AddressSanitizer and UBSan on.
- 9 unit tests cover the CRC check value, encode/decode round trips, a single flipped bit, every decode error, sequence gaps, duplicates, reordering, wraparound and per-vehicle isolation.
- An end-to-end test runs the real gateway and simulator over UDP and checks the counts.
- `cppcheck` static analysis.

## Project layout

```
include/   frame.hpp (wire format, CRC, codec), tracker.hpp (sequence tracking)
src/       frame.cpp, tracker.cpp, main.cpp (UDP socket loop)
tools/     simulator.cpp (UDP frame sender)
tests/     self-contained unit test runner
```

## Next steps

- Forward frames to MQTT or Kafka
- Read real CAN bus data through SocketCAN
- Cross-compile for an ARM telematics unit

## License

MIT

## Author

Venkata Sai Sruthi Chebrolu · [Portfolio](https://sruthichebrolu.github.io) · [LinkedIn](https://www.linkedin.com/in/venkata10)
