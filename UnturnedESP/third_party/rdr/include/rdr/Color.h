#pragma once

#include <cmath>
#include <cstdint>

namespace rdr {

struct Color {
    uint32_t packed = 0;

    constexpr Color() = default;
    constexpr explicit Color(uint32_t rgbaPacked) : packed(rgbaPacked) {}
    constexpr Color(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
        : packed(static_cast<uint32_t>(r) | (static_cast<uint32_t>(g) << 8) |
                 (static_cast<uint32_t>(b) << 16) | (static_cast<uint32_t>(a) << 24)) {}

    constexpr uint8_t R() const { return static_cast<uint8_t>(packed & 0xFFu); }
    constexpr uint8_t G() const { return static_cast<uint8_t>((packed >> 8) & 0xFFu); }
    constexpr uint8_t B() const { return static_cast<uint8_t>((packed >> 16) & 0xFFu); }
    constexpr uint8_t A() const { return static_cast<uint8_t>((packed >> 24) & 0xFFu); }

    constexpr Color WithAlpha(uint8_t a) const {
        return Color((packed & 0x00FFFFFFu) | (static_cast<uint32_t>(a) << 24));
    }

    Color MulAlpha(float f) const {
        return WithAlpha(static_cast<uint8_t>(Clamp01(f) * static_cast<float>(A()) + 0.5f));
    }

    static Color FromFloat(float r, float g, float b, float a = 1.0f) {
        return Color(ToByte(r), ToByte(g), ToByte(b), ToByte(a));
    }

    static Color FromHSV(float h, float s, float v, float a = 1.0f) {
        h -= std::floor(h);
        if (s <= 0.0f) return FromFloat(v, v, v, a);
        const float hh = h * 6.0f;
        const int sector = static_cast<int>(hh) % 6;
        const float f = hh - std::floor(hh);
        const float p = v * (1.0f - s);
        const float q = v * (1.0f - s * f);
        const float t = v * (1.0f - s * (1.0f - f));
        switch (sector) {
        case 0: return FromFloat(v, t, p, a);
        case 1: return FromFloat(q, v, p, a);
        case 2: return FromFloat(p, v, t, a);
        case 3: return FromFloat(p, q, v, a);
        case 4: return FromFloat(t, p, v, a);
        default: return FromFloat(v, p, q, a);
        }
    }

    void ToHSV(float& h, float& s, float& v) const {
        const float r = R() / 255.0f;
        const float g = G() / 255.0f;
        const float b = B() / 255.0f;
        const float mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
        const float mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
        const float d = mx - mn;
        v = mx;
        s = mx > 0.0f ? d / mx : 0.0f;
        if (d <= 0.0f) {
            h = 0.0f;
            return;
        }
        if (mx == r)
            h = (g - b) / d + (g < b ? 6.0f : 0.0f);
        else if (mx == g)
            h = (b - r) / d + 2.0f;
        else
            h = (r - g) / d + 4.0f;
        h /= 6.0f;
    }

    static Color Lerp(Color a, Color b, float t) {
        t = Clamp01(t);
        auto mix = [t](uint8_t x, uint8_t y) {
            return static_cast<uint8_t>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t + 0.5f);
        };
        return Color(mix(a.R(), b.R()), mix(a.G(), b.G()), mix(a.B(), b.B()), mix(a.A(), b.A()));
    }

    constexpr bool operator==(const Color& o) const { return packed == o.packed; }

private:
    static constexpr float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
    static uint8_t ToByte(float v) { return static_cast<uint8_t>(Clamp01(v) * 255.0f + 0.5f); }
};

}
