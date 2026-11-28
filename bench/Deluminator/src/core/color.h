#pragma once

#include <stdint.h>

namespace dl {

struct Rgb {
    uint8_t r, g, b;
};

inline bool operator==(Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
inline bool operator!=(Rgb a, Rgb b) { return !(a == b); }
inline bool isOff(Rgb c) { return c.r == 0 && c.g == 0 && c.b == 0; }

inline Rgb scaleColor(Rgb c, uint8_t level) {
    return Rgb{static_cast<uint8_t>(c.r * level / 255), static_cast<uint8_t>(c.g * level / 255),
               static_cast<uint8_t>(c.b * level / 255)};
}

inline Rgb mixColors(Rgb a, Rgb b) {
    const uint16_t r = (a.r + b.r + 1) / 2;
    const uint16_t g = (a.g + b.g + 1) / 2;
    const uint16_t bl = (a.b + b.b + 1) / 2;
    uint16_t m = r > g ? r : g;
    if (bl > m) m = bl;
    if (m == 0) return Rgb{0, 0, 0};
    return Rgb{static_cast<uint8_t>((r * 255 + m / 2) / m), static_cast<uint8_t>((g * 255 + m / 2) / m),
               static_cast<uint8_t>((bl * 255 + m / 2) / m)};
}

inline uint8_t lerpChannel(uint8_t from, uint8_t to, uint32_t t, uint32_t span) {
    const int32_t delta = static_cast<int32_t>(to) - static_cast<int32_t>(from);
    return static_cast<uint8_t>(static_cast<int32_t>(from) + delta * static_cast<int32_t>(t) / static_cast<int32_t>(span));
}

inline Rgb lerpColor(Rgb from, Rgb to, uint16_t t, uint16_t span) {
    if (span == 0 || t >= span) return to;
    return Rgb{lerpChannel(from.r, to.r, t, span), lerpChannel(from.g, to.g, t, span),
               lerpChannel(from.b, to.b, t, span)};
}

}  // namespace dl
