// Binary telemetry frame sent by a vehicle unit over UDP.
//
// Wire format (little-endian, 24 bytes):
//   offset size field
//   0      2    magic       0x54 0x47 ("TG")
//   2      1    version     1
//   3      1    flags       bit0 = ignition on, bit1 = fault present
//   4      4    vehicle_id
//   8      4    sequence    increments by 1 per frame
//   12     4    timestamp   seconds since epoch
//   16     2    speed       km/h * 10
//   18     2    rpm
//   20     1    fuel_pct    0..100
//   21     1    coolant_c   degrees C + 40 (so -40..215 fits in a byte)
//   22     2    crc16       CRC-16/CCITT-FALSE over bytes 0..21
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace tg {

inline constexpr std::size_t kFrameSize = 24;
inline constexpr std::uint8_t kVersion = 1;

struct Frame {
    std::uint8_t flags = 0;
    std::uint32_t vehicle_id = 0;
    std::uint32_t sequence = 0;
    std::uint32_t timestamp = 0;
    double speed_kmh = 0.0;
    std::uint16_t rpm = 0;
    std::uint8_t fuel_pct = 0;
    int coolant_c = 0;

    bool ignition() const { return flags & 0x01; }
    bool fault() const { return flags & 0x02; }
};

enum class DecodeError { TooShort, BadMagic, BadVersion, BadCrc, OutOfRange };

struct DecodeResult {
    std::optional<Frame> frame;
    std::optional<DecodeError> error;
};

std::uint16_t crc16_ccitt(std::span<const std::uint8_t> data);

std::array<std::uint8_t, kFrameSize> encode(const Frame& f);
DecodeResult decode(std::span<const std::uint8_t> bytes);

const char* to_string(DecodeError e);
std::string to_json(const Frame& f);

}  // namespace tg
