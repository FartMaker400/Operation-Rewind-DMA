// R6Offline-DMA/Vector.h
#pragma once
#include <cmath>

class Vector2
{
public:
    float x = 0.f;
    float y = 0.f;

    Vector2() = default;
    Vector2(float _x, float _y) : x(_x), y(_y) {}

    Vector2& operator+=(const Vector2& v)
    {
        x += v.x;
        y += v.y;
        return *this;
    }

    bool equals(const Vector2& other) const
    {
        return (x == other.x && y == other.y);
    }
};

class Vector3
{
public:
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;

    Vector3() = default;
    Vector3(float _x, float _y, float _z) : x(_x), y(_y), z(_z) {}

    Vector3 operator+(const Vector3& v) const { return { x + v.x, y + v.y, z + v.z }; }
    Vector3 operator-(const Vector3& v) const { return { x - v.x, y - v.y, z - v.z }; }
    Vector3 operator-() const { return { -x, -y, -z }; }
    Vector3 operator*(float s) const { return { x * s, y * s, z * s }; }
    Vector3 operator/(float s) const { return { x / s, y / s, z / s }; }

    Vector3& operator+=(const Vector3& v) { x += v.x; y += v.y; z += v.z; return *this; }
    Vector3& operator-=(const Vector3& v) { x -= v.x; y -= v.y; z -= v.z; return *this; }
    Vector3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
    Vector3& operator/=(float s) { x /= s; y /= s; z /= s; return *this; }

    bool operator==(const Vector3& v) const { return x == v.x && y == v.y && z == v.z; }
    bool operator!=(const Vector3& v) const { return !(*this == v); }

    float Dot(const Vector3& v) const
    {
        return x * v.x + y * v.y + z * v.z;
    }

    float Distance(const Vector3& v) const
    {
        float dx = v.x - x;
        float dy = v.y - y;
        float dz = v.z - z;
        return std::sqrtf(dx * dx + dy * dy + dz * dz);
    }

    float Length() const
    {
        return std::sqrtf(x * x + y * y + z * z);
    }

    bool IsZero() const
    {
        return (x == 0.f && y == 0.f && z == 0.f);
    }

    bool IsFinite() const
    {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }

    void NormalizeVec()
    {
        float len = Length();
        if (len > 1e-6f)
        {
            x /= len;
            y /= len;
            z /= len;
        }
    }

    bool Normalize()
    {
        if (!IsFinite()) return false;
        if (x > 180.f) x -= 360.f;
        if (x < -180.f) x += 360.f;
        if (y > 180.f) y -= 360.f;
        if (y < -180.f) y += 360.f;
        return x >= -180.f && x <= 180.f && y >= -180.f && y <= 180.f;
    }

    void Clamp()
    {
        if (x > 75.f) x = 75.f;
        else if (x < -75.f) x = -75.f;
        if (z < -180.f) z += 360.f;
        else if (z > 180.f) z -= 360.f;
        y = 0.f;
    }
};

class Vector4
{
public:
    float x = 0.f;
    float y = 0.f;
    float z = 0.f;
    float w = 0.f;

    Vector4() = default;
    Vector4(float _x, float _y, float _z, float _w) : x(_x), y(_y), z(_z), w(_w) {}

    Vector4 operator-(const Vector4& v) const { return { x - v.x, y - v.y, z - v.z, w - v.w }; }
};

inline float DistanceVec2(const Vector2& src, const Vector2& dst)
{
    float dx = src.x - dst.x;
    float dy = src.y - dst.y;
    return std::sqrtf(dx * dx + dy * dy);
}

inline float DistanceVec3(const Vector3& src, const Vector3& dst)
{
    return src.Distance(dst);
}
