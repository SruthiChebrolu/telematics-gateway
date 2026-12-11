// Small self-contained test runner, so the project builds with no downloads.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "frame.hpp"
#include "tracker.hpp"

namespace {
int g_failures = 0;
std::vector<std::pair<const char*, std::function<void()>>>& tests() {
    static std::vector<std::pair<const char*, std::function<void()>>> t;
    return t;
}
struct Reg { Reg(const char* n, std::function<void()> f) { tests().emplace_back(n, std::move(f)); } };
#define TEST(name) static void name(); static Reg reg_##name(#name, name); static void name()
#define CHECK(cond) do { if (!(cond)) { std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

tg::Frame sample() {
    tg::Frame f;
    f.flags = 0x03;
    f.vehicle_id = 4021;
    f.sequence = 7;
    f.timestamp = 1765000000;
    f.speed_kmh = 88.4;
    f.rpm = 2450;
    f.fuel_pct = 63;
    f.coolant_c = -12;
    return f;
}
}  // namespace

TEST(crc_matches_known_check_value) {
    const char* s = "123456789";
    auto crc = tg::crc16_ccitt({reinterpret_cast<const std::uint8_t*>(s), std::strlen(s)});
    CHECK(crc == 0x29B1);  // standard CRC-16/CCITT-FALSE check value
}

TEST(encode_then_decode_round_trips) {
    auto bytes = tg::encode(sample());
    auto r = tg::decode(bytes);
    CHECK(r.frame.has_value());
    CHECK(r.frame->vehicle_id == 4021);
    CHECK(r.frame->sequence == 7);
    CHECK(std::fabs(r.frame->speed_kmh - 88.4) < 1e-9);
    CHECK(r.frame->rpm == 2450);
    CHECK(r.frame->fuel_pct == 63);
    CHECK(r.frame->coolant_c == -12);
    CHECK(r.frame->ignition() && r.frame->fault());
}

TEST(single_flipped_bit_is_caught_by_crc) {
    auto bytes = tg::encode(sample());
    bytes[17] ^= 0x01;
    auto r = tg::decode(bytes);
    CHECK(!r.frame && r.error == tg::DecodeError::BadCrc);
}

TEST(short_magic_and_version_errors) {
    auto bytes = tg::encode(sample());
    CHECK(tg::decode(std::span(bytes).first(10)).error == tg::DecodeError::TooShort);
    auto bad_magic = bytes; bad_magic[0] = 'X';
    CHECK(tg::decode(bad_magic).error == tg::DecodeError::BadMagic);
    auto bad_ver = bytes; bad_ver[2] = 9;
    CHECK(tg::decode(bad_ver).error == tg::DecodeError::BadVersion);
}

TEST(impossible_values_are_rejected) {
    auto f = sample();
    f.fuel_pct = 150;
    CHECK(tg::decode(tg::encode(f)).error == tg::DecodeError::OutOfRange);
}

TEST(json_output_is_stable) {
    CHECK(tg::to_json(sample()) ==
          "{\"vehicle_id\":4021,\"seq\":7,\"ts\":1765000000,\"speed_kmh\":88.4,\"rpm\":2450,"
          "\"fuel_pct\":63,\"coolant_c\":-12,\"ignition\":true,\"fault\":true}");
}

TEST(tracker_detects_gaps_duplicates_and_reordering) {
    tg::Tracker t;
    auto f = sample();
    f.sequence = 1; CHECK(t.observe(f) == tg::SeqStatus::First);
    f.sequence = 2; CHECK(t.observe(f) == tg::SeqStatus::InOrder);
    f.sequence = 5; CHECK(t.observe(f) == tg::SeqStatus::Gap);
    f.sequence = 5; CHECK(t.observe(f) == tg::SeqStatus::Duplicate);
    f.sequence = 4; CHECK(t.observe(f) == tg::SeqStatus::OutOfOrder);
    CHECK(t.stats().accepted == 3);
    CHECK(t.stats().dropped == 2);
    CHECK(t.stats().duplicates == 1);
    CHECK(t.stats().out_of_order == 1);
}

TEST(tracker_handles_sequence_wraparound) {
    tg::Tracker t;
    auto f = sample();
    f.sequence = 0xFFFFFFFFu; t.observe(f);
    f.sequence = 0;           CHECK(t.observe(f) == tg::SeqStatus::InOrder);
}

TEST(tracker_keeps_vehicles_separate) {
    tg::Tracker t;
    auto a = sample(); a.vehicle_id = 1; a.sequence = 10;
    auto b = sample(); b.vehicle_id = 2; b.sequence = 3;
    CHECK(t.observe(a) == tg::SeqStatus::First);
    CHECK(t.observe(b) == tg::SeqStatus::First);
    a.sequence = 11; CHECK(t.observe(a) == tg::SeqStatus::InOrder);
}

int main() {
    for (auto& [name, fn] : tests()) {
        int before = g_failures;
        fn();
        std::printf("%s %s\n", g_failures == before ? "PASS" : "FAIL", name);
    }
    std::printf("\n%zu tests, %d failed checks\n", tests().size(), g_failures);
    return g_failures == 0 ? 0 : 1;
}
