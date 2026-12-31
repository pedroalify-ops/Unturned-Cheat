#pragma once

#include <cmath>

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

namespace rdr {

inline constexpr float kPi = 3.14159265358979323846f;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}

    constexpr Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
    constexpr Vec2 operator/(float s) const { return {x / s, y / s}; }
    constexpr Vec2 operator-() const { return {-x, -y}; }
    constexpr Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    constexpr Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
    constexpr Vec2& operator*=(float s) { x *= s; y *= s; return *this; }
    constexpr bool operator==(const Vec2& o) const { return x == o.x && y == o.y; }
};

inline constexpr float Dot(const Vec2& a, const Vec2& b) { return a.x * b.x + a.y * b.y; }
inline constexpr float LengthSq(const Vec2& v) { return v.x * v.x + v.y * v.y; }
inline float Length(const Vec2& v) { return std::sqrt(LengthSq(v)); }
inline Vec2 Normalize(const Vec2& v) {
    const float l2 = LengthSq(v);
    if (l2 <= 0.0f) return {};
    return v * (1.0f / std::sqrt(l2));
}
inline constexpr float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline constexpr float Lerp(float a, float b, float t) { return a + (b - a) * t; }
inline constexpr Vec2 Min(const Vec2& a, const Vec2& b) { return {a.x < b.x ? a.x : b.x, a.y < b.y ? a.y : b.y}; }
inline constexpr Vec2 Max(const Vec2& a, const Vec2& b) { return {a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y}; }
inline Vec2 Round(const Vec2& v) { return {std::floor(v.x + 0.5f), std::floor(v.y + 0.5f)}; }

struct Rect {
    Vec2 min;
    Vec2 max;

    constexpr Rect() = default;
    constexpr Rect(const Vec2& mn, const Vec2& mx) : min(mn), max(mx) {}
    constexpr Rect(float x0, float y0, float x1, float y1) : min(x0, y0), max(x1, y1) {}

    constexpr float Width() const { return max.x - min.x; }
    constexpr float Height() const { return max.y - min.y; }
    constexpr Vec2 Size() const { return {max.x - min.x, max.y - min.y}; }
    constexpr Vec2 Center() const { return {(min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f}; }
    constexpr bool Empty() const { return max.x <= min.x || max.y <= min.y; }
    constexpr bool Contains(const Vec2& p) const { return p.x >= min.x && p.y >= min.y && p.x < max.x && p.y < max.y; }
    constexpr Rect Intersect(const Rect& o) const { return {Max(min, o.min), Min(max, o.max)}; }
    constexpr Rect Expand(float a) const { return {min.x - a, min.y - a, max.x + a, max.y + a}; }
    constexpr bool operator==(const Rect& o) const { return min == o.min && max == o.max; }
};

}
