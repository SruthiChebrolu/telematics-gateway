#include "tracker.hpp"

namespace tg {

SeqStatus Tracker::observe(const Frame& f) {
    auto it = last_seq_.find(f.vehicle_id);
    if (it == last_seq_.end()) {
        last_seq_[f.vehicle_id] = f.sequence;
        ++stats_.accepted;
        return SeqStatus::First;
    }

    const std::uint32_t last = it->second;
    if (f.sequence == last) {
        ++stats_.duplicates;
        return SeqStatus::Duplicate;
    }
    // Unsigned subtraction handles 32-bit sequence wraparound.
    const std::uint32_t delta = f.sequence - last;
    if (delta > 0x80000000u) {  // sequence went backwards
        ++stats_.out_of_order;
        return SeqStatus::OutOfOrder;
    }

    it->second = f.sequence;
    ++stats_.accepted;
    if (delta == 1) return SeqStatus::InOrder;
    stats_.dropped += delta - 1;
    return SeqStatus::Gap;
}

}  // namespace tg
