#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cs2bc::view_control {
struct Target
{
    bool world;
    float x, y, z;

    bool Valid() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(z); }
};

struct Angles
{
    float pitch, yaw;
};

inline float NormalizeYaw(float yaw)
{
    if (yaw >= -180.0F && yaw < 180.0F) return yaw;
    yaw = std::fmod(yaw, 360.0F);
    if (yaw >= 180.0F) return yaw - 360.0F;
    return yaw < -180.0F ? yaw + 360.0F : yaw;
}

inline Angles Fixed(float pitch, float yaw) { return { std::clamp(pitch, -89.0F, 89.0F), NormalizeYaw(yaw) }; }

inline bool LookAt(const Target& target, const float (&eye)[3], float currentYaw, Angles& out)
{
    const double dx = double(target.x) - eye[0];
    const double dy = double(target.y) - eye[1];
    const double dz = double(target.z) - eye[2];
    const double horizontal = std::hypot(dx, dy);
    if (!std::isfinite(horizontal) || !std::isfinite(dz) || (horizontal == 0 && dz == 0)) return false;

    constexpr double degrees = 180.0 / std::numbers::pi;
    const float yaw = horizontal == 0 ? currentYaw : static_cast<float>(std::atan2(dy, dx) * degrees);
    out = Fixed(static_cast<float>(-std::atan2(dz, horizontal) * degrees), yaw);
    return std::isfinite(out.yaw);
}
} // namespace cs2bc::view_control
