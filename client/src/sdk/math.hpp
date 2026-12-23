#pragma once

#include <cmath>

namespace sinewave::sdk {

struct Vector2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Vector {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vector() = default;
    constexpr Vector(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    Vector operator+(const Vector& other) const { return {x + other.x, y + other.y, z + other.z}; }
    Vector operator-(const Vector& other) const { return {x - other.x, y - other.y, z - other.z}; }
    Vector operator*(float scalar) const { return {x * scalar, y * scalar, z * scalar}; }
    Vector operator/(float scalar) const { return {x / scalar, y / scalar, z / scalar}; }

    Vector& operator+=(const Vector& other) {
        x += other.x; y += other.y; z += other.z;
        return *this;
    }
    Vector& operator-=(const Vector& other) {
        x -= other.x; y -= other.y; z -= other.z;
        return *this;
    }

    float dot(const Vector& other) const { return x * other.x + y * other.y + z * other.z; }
    float length() const { return std::sqrt(x * x + y * y + z * z); }
    float length_sqr() const { return x * x + y * y + z * z; }

    Vector cross(const Vector& other) const {
        return {
            y * other.z - z * other.y,
            z * other.x - x * other.z,
            x * other.y - y * other.x,
        };
    }
};

struct QAngle {
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
};

struct Matrix3x4 {
    float m[3][4]{};
};

} // namespace sinewave::sdk
