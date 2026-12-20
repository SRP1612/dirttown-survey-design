// Native flags use the low bits. Extra S&D slots are sparse: a large slot
// number must never cause a large allocation or an out-of-range bit shift.
#pragma once
#include <unordered_set>

namespace slots {
inline bool NativeFlag(unsigned bits, int slot) {
    return slot >= 0 && slot < 8 && ((bits >> slot) & 1u) != 0;
}
class Mask {
    unsigned low = 0;
    std::unordered_set<int> extra;
public:
    Mask(unsigned bits = 0) : low(bits) {}
    unsigned Native() const { return low & 255u; }
    bool Has(int slot) const {
        if (slot < 0) return false;
        return slot < 32 ? ((low >> slot) & 1u) != 0 : extra.contains(slot);
    }
    void Set(int slot, bool on = true) {
        if (slot < 0) return;
        if (slot < 32) {
            if (on) low |= 1u << slot;
            else low &= ~(1u << slot);
        } else if (on) extra.insert(slot);
        else extra.erase(slot);
    }
    void Toggle(int slot) { Set(slot, !Has(slot)); }
    friend bool operator==(const Mask&, const Mask&) = default;
    friend Mask operator|(Mask a, const Mask& b) {
        a.low |= b.low;
        a.extra.insert(b.extra.begin(), b.extra.end());
        return a;
    }
    friend Mask operator|(Mask a, unsigned b) { a.low |= b; return a; }
    friend Mask operator|(unsigned a, Mask b) { return b | a; }
};
} // namespace slots
