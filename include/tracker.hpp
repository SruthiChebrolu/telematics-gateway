// Tracks per-vehicle sequence numbers to detect dropped, duplicate and
// out-of-order UDP frames, and keeps gateway statistics.
#pragma once

#include <cstdint>
#include <unordered_map>

#include "frame.hpp"

namespace tg {

enum class SeqStatus { First, InOrder, Gap, Duplicate, OutOfOrder };

struct Stats {
    std::uint64_t accepted = 0;
    std::uint64_t rejected = 0;
    std::uint64_t dropped = 0;     // frames missing according to sequence gaps
    std::uint64_t duplicates = 0;
    std::uint64_t out_of_order = 0;
};

class Tracker {
public:
    SeqStatus observe(const Frame& f);
    void reject() { ++stats_.rejected; }
    const Stats& stats() const { return stats_; }

private:
    std::unordered_map<std::uint32_t, std::uint32_t> last_seq_;
    Stats stats_;
};

}  // namespace tg
