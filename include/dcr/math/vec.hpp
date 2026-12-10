#pragma once

#include "dcr/math/scalar.hpp"

#include <cmath>
#include <optional>

namespace dcr {

struct Vec2 {
    float x{};
    float y{};

    [[nodiscard]] constexpr Vec2 operator+(const Vec2& rhs) const noexcept {
        return {x + rhs.x, y + rhs.y};
    }
    [[nodiscard]] constexpr Vec2 operator-(const Vec2& rhs) const noexcept {
        return {x - rhs.x, y - rhs.y};
    }
    [[nodiscard]] constexpr Vec2 operator*(float scalar) const noexcept {
        return {x * scalar, y * scalar};
    }
    [[nodiscard]] constexpr Vec2 operator/(float scalar) const noexcept {
        return {x / scalar, y / scalar};
    }
    [[nodiscard]] constexpr Vec2 operator-() const noexcept {
        return {-x, -y};
    }
    Vec2& operator+=(const Vec2& rhs) noexcept {
        x += rhs.x;
        y += rhs.y;
        return *this;
    }
    Vec2& operator-=(const Vec2& rhs) noexcept {
        x -= rhs.x;
        y -= rhs.y;
        return *this;
    }
    Vec2& operator*=(float scalar) noexcept {
        x *= scalar;
        y *= scalar;
        return *this;
    }
};

[[nodiscard]] constexpr float dot(const Vec2& a, const Vec2& b) noexcept {
    return a.x * b.x + a.y * b.y;
}

[[nodiscard]] constexpr float cross(const Vec2& a, const Vec2& b) noexcept {
    return a.x * b.y - a.y * b.x;
}

[[nodiscard]] inline float length(const Vec2& value) noexcept {
    return std::sqrt(dot(value, value));
}

[[nodiscard]] inline std::optional<Vec2> normalized(const Vec2& value, float epsilon = kEpsilon) noexcept {
    const float squaredLength = dot(value, value);
    if (squaredLength <= epsilon * epsilon) {
        return std::nullopt;
    }
    return value / std::sqrt(squaredLength);
}

[[nodiscard]] inline Vec2 normalizeOr(const Vec2& value, const Vec2& fallback = {}, float epsilon = kEpsilon) noexcept {
    const auto result = normalized(value, epsilon);
    return result.has_value() ? *result : fallback;
}

struct Vec3 {
    float x{};
    float y{};
    float z{};

    [[nodiscard]] constexpr Vec3 operator+(const Vec3& rhs) const noexcept {
        return {x + rhs.x, y + rhs.y, z + rhs.z};
    }
    [[nodiscard]] constexpr Vec3 operator-(const Vec3& rhs) const noexcept {
        return {x - rhs.x, y - rhs.y, z - rhs.z};
    }
    [[nodiscard]] constexpr Vec3 operator*(float scalar) const noexcept {
        return {x * scalar, y * scalar, z * scalar};
    }
    [[nodiscard]] constexpr Vec3 operator/(float scalar) const noexcept {
        return {x / scalar, y / scalar, z / scalar};
    }
    [[nodiscard]] constexpr Vec3 operator-() const noexcept {
        return {-x, -y, -z};
    }
    Vec3& operator+=(const Vec3& rhs) noexcept {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        return *this;
    }
    Vec3& operator-=(const Vec3& rhs) noexcept {
        x -= rhs.x;
        y -= rhs.y;
        z -= rhs.z;
        return *this;
    }
    Vec3& operator*=(float scalar) noexcept {
        x *= scalar;
        y *= scalar;
        z *= scalar;
        return *this;
    }
};

[[nodiscard]] constexpr Vec3 operator*(float scalar, const Vec3& value) noexcept {
    return value * scalar;
}

[[nodiscard]] constexpr float dot(const Vec3& a, const Vec3& b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] constexpr Vec3 cross(const Vec3& a, const Vec3& b) noexcept {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

[[nodiscard]] constexpr float lengthSquared(const Vec3& value) noexcept {
    return dot(value, value);
}

[[nodiscard]] inline float length(const Vec3& value) noexcept {
    return std::sqrt(lengthSquared(value));
}

[[nodiscard]] inline std::optional<Vec3> normalized(const Vec3& value, float epsilon = kEpsilon) noexcept {
    const float squaredLength = lengthSquared(value);
    if (squaredLength <= epsilon * epsilon) {
        return std::nullopt;
    }
    return value / std::sqrt(squaredLength);
}

[[nodiscard]] inline Vec3 normalizeOr(const Vec3& value, const Vec3& fallback = {}, float epsilon = kEpsilon) noexcept {
    const auto result = normalized(value, epsilon);
    return result.has_value() ? *result : fallback;
}

struct Vec4 {
    float x{};
    float y{};
    float z{};
    float w{};

    [[nodiscard]] constexpr Vec4 operator+(const Vec4& rhs) const noexcept {
        return {x + rhs.x, y + rhs.y, z + rhs.z, w + rhs.w};
    }
    [[nodiscard]] constexpr Vec4 operator-(const Vec4& rhs) const noexcept {
        return {x - rhs.x, y - rhs.y, z - rhs.z, w - rhs.w};
    }
    [[nodiscard]] constexpr Vec4 operator*(float scalar) const noexcept {
        return {x * scalar, y * scalar, z * scalar, w * scalar};
    }
    Vec4& operator+=(const Vec4& rhs) noexcept {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        w += rhs.w;
        return *this;
    }
};

[[nodiscard]] constexpr Vec4 operator*(float scalar, const Vec4& value) noexcept {
    return value * scalar;
}

} // namespace dcr
