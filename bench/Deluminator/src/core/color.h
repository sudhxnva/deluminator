#pragma once

#include <stdint.h>

namespace dl {

struct Rgb {
    uint8_t r, g, b;
};

inline bool operator==(Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
inline bool operator!=(Rgb a, Rgb b) { return !(a == b); }
inline bool isOff(Rgb c) { return c.r == 0 && c.g == 0 && c.b == 0; }

}  // namespace dl
