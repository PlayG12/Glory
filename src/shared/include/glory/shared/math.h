#pragma once

#include <algorithm>
#include <cmath>

namespace glory {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    Vec2 operator+(const Vec2& other) const { return {x + other.x, y + other.y}; }
    Vec2 operator-(const Vec2& other) const { return {x - other.x, y - other.y}; }
    Vec2 operator*(float scalar) const { return {x * scalar, y * scalar}; }

    Vec2& operator+=(const Vec2& other) {
        x += other.x;
        y += other.y;
        return *this;
    }

    float length_squared() const { return x * x + y * y; }
    float length() const { return std::sqrt(length_squared()); }

    Vec2 normalized() const {
        const float len = length();
        return len > 1e-6f ? Vec2{x / len, y / len} : Vec2{};
    }
};

inline float clampf(float value, float low, float high) {
    return std::clamp(value, low, high);
}

// 将圆心位置限制在带半径边距的世界范围内
inline Vec2 clamp_to_world(Vec2 position, float radius, float width, float height) {
    position.x = clampf(position.x, radius, width - radius);
    position.y = clampf(position.y, radius, height - radius);
    return position;
}

} // namespace glory
