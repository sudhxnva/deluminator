#pragma once

#include <stddef.h>
#include <stdint.h>

#include "color.h"

namespace dl {

constexpr uint8_t kStackRecordVersion = 1;

#pragma pack(push, 1)
struct StackRecord {
    uint8_t version;
    uint8_t sideCount;
    uint8_t tipLit;
    Rgb side[4];
    Rgb tip;
};
#pragma pack(pop)
static_assert(sizeof(StackRecord) == 18, "StackRecord must be 18 bytes (3 header + 4*3 side + 3 tip)");

class LightStack {
public:
    static constexpr uint8_t kSideSlots = 4, kCapacity = 5;

    uint8_t count() const { return static_cast<uint8_t>(sideCount_ + (tipLit_ ? 1 : 0)); }
    bool empty() const { return count() == 0; }
    bool full() const { return count() == kCapacity; }
    bool tipLit() const { return tipLit_; }
    Rgb tip() const { return tip_; }
    uint8_t sideCount() const { return sideCount_; }
    Rgb side(uint8_t slot) const { return slot < sideCount_ ? side_[slot] : Rgb{0, 0, 0}; }

    bool capture(Rgb c) {
        if (tipLit_ || full()) return false;
        tip_ = c;
        tipLit_ = true;
        return true;
    }

    bool settle(uint8_t &toSlot) {
        if (!tipLit_ || sideCount_ >= kSideSlots) return false;
        toSlot = sideCount_;
        side_[sideCount_++] = tip_;
        tip_ = Rgb{0, 0, 0};
        tipLit_ = false;
        return true;
    }

    bool raiseTop(uint8_t &fromSlot) {
        if (tipLit_ || sideCount_ == 0) return false;
        fromSlot = static_cast<uint8_t>(sideCount_ - 1);
        tip_ = side_[fromSlot];
        side_[fromSlot] = Rgb{0, 0, 0};
        --sideCount_;
        tipLit_ = true;
        return true;
    }

    bool takeTip(Rgb &out) {
        if (!tipLit_) return false;
        out = tip_;
        tip_ = Rgb{0, 0, 0};
        tipLit_ = false;
        return true;
    }

    void clear() {
        for (uint8_t i = 0; i < kSideSlots; ++i) side_[i] = Rgb{0, 0, 0};
        tip_ = Rgb{0, 0, 0};
        sideCount_ = 0;
        tipLit_ = false;
    }

    StackRecord toRecord() const {
        StackRecord r;
        r.version = kStackRecordVersion;
        r.sideCount = sideCount_;
        r.tipLit = tipLit_ ? 1 : 0;
        for (uint8_t i = 0; i < kSideSlots; ++i) r.side[i] = i < sideCount_ ? side_[i] : Rgb{0, 0, 0};
        r.tip = tipLit_ ? tip_ : Rgb{0, 0, 0};
        return r;
    }

    bool fromRecord(const StackRecord &r) {
        if (r.version != kStackRecordVersion || r.sideCount > kSideSlots || r.tipLit > 1) return false;
        clear();
        sideCount_ = r.sideCount;
        for (uint8_t i = 0; i < sideCount_; ++i) side_[i] = r.side[i];
        tipLit_ = r.tipLit == 1;
        if (tipLit_) tip_ = r.tip;
        return true;
    }

private:
    Rgb side_[kSideSlots] = {};
    Rgb tip_ = {0, 0, 0};
    uint8_t sideCount_ = 0;
    bool tipLit_ = false;
};

}  // namespace dl
