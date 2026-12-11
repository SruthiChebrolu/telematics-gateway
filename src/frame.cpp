#include "frame.hpp"

#include <cmath>
#include <cstdio>

namespace tg {
namespace {

void put_u16(std::uint8_t* p, std::uint16_t v) {
    p[0] = static_cast<std::uint8_t>(v & 0xFF);
    p[1] = static_cast<std::uint8_t>(v >> 8);
}

void put_u32(std::uint8_t* p, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) p[i] = static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF);
}

std::uint16_t get_u16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

std::uint32_t get_u32(const std::uint8_t* p) {
    std::uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= static_cast<std::uint32_t>(p[i]) << (8 * i);
    return v;
}

}  // namespace

std::uint16_t crc16_ccitt(std::span<const std::uint8_t> data) {
    std::uint16_t crc = 0xFFFF;
    for (std::uint8_t byte : data) {
        crc ^= static_cast<std::uint16_t>(byte) << 8;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000) ? static_cast<std::uint16_t>((crc << 1) ^ 0x1021)
                                 : static_cast<std::uint16_t>(crc << 1);
        }
    }
    return crc;
}

std::array<std::uint8_t, kFrameSize> encode(const Frame& f) {
    std::array<std::uint8_t, kFrameSize> b{};
    b[0] = 'T';
    b[1] = 'G';
    b[2] = kVersion;
    b[3] = f.flags;
    put_u32(&b[4], f.vehicle_id);
    put_u32(&b[8], f.sequence);
    put_u32(&b[12], f.timestamp);
    put_u16(&b[16], static_cast<std::uint16_t>(std::lround(f.speed_kmh * 10.0)));
    put_u16(&b[18], f.rpm);
    b[20] = f.fuel_pct;
    b[21] = static_cast<std::uint8_t>(f.coolant_c + 40);
    put_u16(&b[22], crc16_ccitt(std::span<const std::uint8_t>(b.data(), 22)));
    return b;
}

DecodeResult decode(std::span<const std::uint8_t> bytes) {
    if (bytes.size() < kFrameSize) return {std::nullopt, DecodeError::TooShort};
    const std::uint8_t* p = bytes.data();
    if (p[0] != 'T' || p[1] != 'G') return {std::nullopt, DecodeError::BadMagic};
    if (p[2] != kVersion) return {std::nullopt, DecodeError::BadVersion};
    if (crc16_ccitt(bytes.first(22)) != get_u16(&p[22])) return {std::nullopt, DecodeError::BadCrc};

    Frame f;
    f.flags = p[3];
    f.vehicle_id = get_u32(&p[4]);
    f.sequence = get_u32(&p[8]);
    f.timestamp = get_u32(&p[12]);
    f.speed_kmh = get_u16(&p[16]) / 10.0;
    f.rpm = get_u16(&p[18]);
    f.fuel_pct = p[20];
    f.coolant_c = static_cast<int>(p[21]) - 40;

    // Physically impossible values usually mean a sender bug, so reject them.
    if (f.fuel_pct > 100 || f.speed_kmh > 400.0 || f.rpm > 12000) {
        return {std::nullopt, DecodeError::OutOfRange};
    }
    return {f, std::nullopt};
}

const char* to_string(DecodeError e) {
    switch (e) {
        case DecodeError::TooShort: return "too_short";
        case DecodeError::BadMagic: return "bad_magic";
        case DecodeError::BadVersion: return "bad_version";
        case DecodeError::BadCrc: return "bad_crc";
        case DecodeError::OutOfRange: return "out_of_range";
    }
    return "unknown";
}

std::string to_json(const Frame& f) {
    char buf[256];
    std::snprintf(buf, sizeof buf,
                  "{\"vehicle_id\":%u,\"seq\":%u,\"ts\":%u,\"speed_kmh\":%.1f,\"rpm\":%u,"
                  "\"fuel_pct\":%u,\"coolant_c\":%d,\"ignition\":%s,\"fault\":%s}",
                  f.vehicle_id, f.sequence, f.timestamp, f.speed_kmh, f.rpm, f.fuel_pct,
                  f.coolant_c, f.ignition() ? "true" : "false", f.fault() ? "true" : "false");
    return buf;
}

}  // namespace tg
