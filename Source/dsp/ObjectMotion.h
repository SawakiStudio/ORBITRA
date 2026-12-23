#pragma once
#include "MotionEngine.h"
#include <algorithm>

namespace atmos
{
inline constexpr const char* objectAxes[] { "objectX", "objectY", "objectZ", "size" };

// Logic's object room has a square footprint. Keep manual coordinates exact,
// and project the polar motion around the listener into the bounded room.
inline Vec3 objectMotion (Vec3 anchor, int motion, float phase, float depth)
{
    if (motion == 0 || depth <= 0.0f)
        return anchor;
    const float radius = std::sqrt (anchor.x * anchor.x + anchor.y * anchor.y + anchor.z * anchor.z);
    const auto base = anglesFromDirection (anchor, 2.0f);
    const auto p = evaluateMotion (motion, phase, depth, base);
    const auto dir = directionFromAngles (p.azimuthDeg, p.elevationDeg);
    const auto r = std::max (0.0f, radius + (p.distanceM - base.distanceM) * 0.5f);
    return { clampValue (dir.x * r, -1, 1), clampValue (dir.y * r, -1, 1), clamp01 (dir.z * r) };
}

inline int objectCC (int axis, float value)
{
    const auto unit = axis < 2 ? (value + 1.f) * .5f : axis == 2 ? value : value * .01f;
    return (int) std::lround (clamp01 (unit) * 127.f);
}
}
