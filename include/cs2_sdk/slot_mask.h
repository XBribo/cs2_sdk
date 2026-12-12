#pragma once

#include <bit>
#include <cstdint>

namespace cs2_sdk {
// Iteration snapshots the mask, so releasing a slot does not disturb the walk.
struct SlotMask
{
    static constexpr int kCapacity = 64;
    uint64_t bits = 0;

    struct Iterator
    {
        uint64_t remaining;
        int operator*() const { return std::countr_zero(remaining); }
        void operator++() { remaining &= remaining - 1; }
        bool operator!=(Iterator other) const { return remaining != other.remaining; }
    };

    Iterator begin() const { return { bits }; }
    Iterator end() const { return { 0 }; }
    void Add(int slot)
    {
        if (slot >= 0 && slot < kCapacity) bits |= uint64_t{ 1 } << slot;
    }
};
} // namespace cs2_sdk
