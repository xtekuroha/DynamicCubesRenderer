#pragma once

#include "dcr/math/vec.hpp"

#include <array>
#include <optional>

namespace dcr {

struct Mat3 {
    std::array<float, 9> values{};

    [[nodiscard]] static constexpr Mat3 identity() noexcept {
        return {{1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F}};
    }

    [[nodiscard]] static constexpr Mat3 diagonal(const Vec3& diagonalValue) noexcept {
        return {{diagonalValue.x, 0.0F, 0.0F, 0.0F, diagonalValue.y, 0.0F, 0.0F, 0.0F, diagonalValue.z}};
    }

    [[nodiscard]] constexpr float& operator()(int row, int column) noexcept {
        return values[static_cast<std::size_t>(row * 3 + column)];
    }

    [[nodiscard]] constexpr float operator()(int row, int column) const noexcept {
        return values[static_cast<std::size_t>(row * 3 + column)];
    }

    [[nodiscard]] constexpr Vec3 operator*(const Vec3& vector) const noexcept {
        return {
            operator()(0, 0) * vector.x + operator()(0, 1) * vector.y + operator()(0, 2) * vector.z,
            operator()(1, 0) * vector.x + operator()(1, 1) * vector.y + operator()(1, 2) * vector.z,
            operator()(2, 0) * vector.x + operator()(2, 1) * vector.y + operator()(2, 2) * vector.z,
        };
    }

    [[nodiscard]] constexpr Mat3 transposed() const noexcept {
        Mat3 result{};
        for (int row = 0; row < 3; ++row) {
            for (int column = 0; column < 3; ++column) {
                result(row, column) = operator()(column, row);
            }
        }
        return result;
    }

    [[nodiscard]] constexpr float determinant() const noexcept {
        return operator()(0, 0) * (operator()(1, 1) * operator()(2, 2) - operator()(1, 2) * operator()(2, 1)) -
               operator()(0, 1) * (operator()(1, 0) * operator()(2, 2) - operator()(1, 2) * operator()(2, 0)) +
               operator()(0, 2) * (operator()(1, 0) * operator()(2, 1) - operator()(1, 1) * operator()(2, 0));
    }
};

[[nodiscard]] constexpr Mat3 operator*(const Mat3& lhs, const Mat3& rhs) noexcept {
    Mat3 result{};
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            float sum = 0.0F;
            for (int inner = 0; inner < 3; ++inner) {
                sum += lhs(row, inner) * rhs(inner, column);
            }
            result(row, column) = sum;
        }
    }
    return result;
}

[[nodiscard]] std::optional<Mat3> inverse(const Mat3& matrix, float epsilon = kEpsilon) noexcept;

struct Mat4 {
    std::array<float, 16> values{};

    [[nodiscard]] static constexpr Mat4 identity() noexcept {
        return {{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F}};
    }

    [[nodiscard]] constexpr float& operator()(int row, int column) noexcept {
        return values[static_cast<std::size_t>(row * 4 + column)];
    }

    [[nodiscard]] constexpr float operator()(int row, int column) const noexcept {
        return values[static_cast<std::size_t>(row * 4 + column)];
    }

    [[nodiscard]] constexpr Vec4 operator*(const Vec4& vector) const noexcept {
        return {
            operator()(0, 0) * vector.x + operator()(0, 1) * vector.y + operator()(0, 2) * vector.z +
                                                                        operator()(0, 3) * vector.w,
            operator()(1, 0) * vector.x + operator()(1, 1) * vector.y + operator()(1, 2) * vector.z +
                                                                        operator()(1, 3) * vector.w,
            operator()(2, 0) * vector.x + operator()(2, 1) * vector.y + operator()(2, 2) * vector.z +
                                                                        operator()(2, 3) * vector.w,
            operator()(3, 0) * vector.x + operator()(3, 1) * vector.y + operator()(3, 2) * vector.z +
                                                                        operator()(3, 3) * vector.w,
        };
    }

    [[nodiscard]] constexpr Vec3 transformPoint(const Vec3& point) const noexcept {
        const Vec4 result = operator*({point.x, point.y, point.z, 1.0F});
        return {result.x, result.y, result.z};
    }

    [[nodiscard]] constexpr Vec3 transformVector(const Vec3& vector) const noexcept {
        const Vec4 result = operator*({vector.x, vector.y, vector.z, 0.0F});
        return {result.x, result.y, result.z};
    }

    [[nodiscard]] Mat4 transposed() const noexcept;
};

[[nodiscard]] Mat4 operator*(const Mat4& lhs, const Mat4& rhs) noexcept;

[[nodiscard]] Mat4 translation(const Vec3& offset) noexcept;
[[nodiscard]] Mat4 scaling(const Vec3& scale) noexcept;
[[nodiscard]] Mat4 rotationX(float angleRadians) noexcept;
[[nodiscard]] Mat4 rotationY(float angleRadians) noexcept;
[[nodiscard]] Mat4 rotationZ(float angleRadians) noexcept;
[[nodiscard]] Mat4 rotationEulerXYZ(const Vec3& anglesRadians) noexcept;
[[nodiscard]] Mat3 rotation3X(float angleRadians) noexcept;
[[nodiscard]] Mat3 rotation3Y(float angleRadians) noexcept;
[[nodiscard]] Mat3 rotation3Z(float angleRadians) noexcept;
[[nodiscard]] Mat3 rotation3EulerXYZ(const Vec3& anglesRadians) noexcept;

[[nodiscard]] Mat4 lookAt(const Vec3& eye, const Vec3& target, const Vec3& up) noexcept;
[[nodiscard]] Mat4 perspective(float verticalFovRadians, float aspect, float nearPlane, float farPlane) noexcept;
[[nodiscard]] Mat4 orthographic(float left, float right, float bottom, float top, float nearPlane,
                                float farPlane) noexcept;
[[nodiscard]] Mat4 orthographic(float verticalHalfHeight, float aspect, float nearPlane, float farPlane) noexcept;
[[nodiscard]] Mat3 normalMatrix(const Mat4& model, float epsilon = kEpsilon) noexcept;

} // namespace dcr
