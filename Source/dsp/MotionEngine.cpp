#include "Phrases.h"
#include <cmath>

namespace atmos
{
namespace
{
constexpr float kTwoPi = 2.0f * kPi;

float sinTurns (float phase, float cycles = 1.0f, float offset = 0.0f) noexcept
{
    return std::sin (kTwoPi * (cycles * phase + offset));
}

SpatialPosition finish (float az, float el, float dist) noexcept
{
    SpatialPosition p;
    p.azimuthDeg = wrapAzimuth (az);
    p.elevationDeg = clampValue (el, kMinElevation, kMaxElevation);
    p.distanceM = clampValue (dist, kMinDistance, kMaxDistance);
    return p;
}

struct StepAnchor
{
    float azimuthOffset;
    float elevationOffset;
    float distanceScale;
};

struct StepPattern
{
    const StepAnchor* anchors = nullptr;
    int anchorCount = 0;
    const unsigned char* sequence = nullptr;
    int stepCount = 0;
    float transitionFraction = 0.12f;
};

// Each anchor is relative to the base position: azimuth offset in degrees,
// elevation offset in degrees, and a multiplier on the base distance.
constexpr StepAnchor kCornerAnchors[] = {
    { -65.0f,  -5.0f, 1.00f }, {  65.0f,  -5.0f, 1.00f },
    { 125.0f,  25.0f, 1.25f }, { -125.0f, 25.0f, 1.25f },
    { -65.0f,  15.0f, 0.90f }, {  65.0f, 15.0f, 0.90f },
    {   0.0f,  65.0f, 0.75f }, { 180.0f, 20.0f, 1.30f }
};

constexpr StepAnchor kLeftRightSnapAnchors[] = {
    { -90.0f, -15.0f, 1.00f }, {  90.0f, -15.0f, 1.00f },
    { -90.0f,  15.0f, 0.85f }, {  90.0f,  15.0f, 0.85f },
    { -90.0f,   0.0f, 1.15f }, {  90.0f,   0.0f, 1.15f },
    { -90.0f,  40.0f, 1.00f }, {  90.0f,  40.0f, 1.00f }
};

constexpr StepAnchor kHeightAnchors[] = {
    {    0.0f, -10.0f, 1.00f }, {    0.0f, 75.0f, 0.85f },
    {  180.0f, -10.0f, 1.20f }, {    0.0f, 70.0f, 0.70f },
    {  -90.0f, -10.0f, 1.00f }, {    0.0f, 75.0f, 0.70f },
    {   90.0f, -10.0f, 1.00f }, {    0.0f, 65.0f, 0.80f }
};

constexpr StepAnchor kTeleportAnchors[] = {
    { -150.0f, -5.0f, 1.20f }, {  80.0f, 35.0f, 0.90f },
    {  -35.0f, 65.0f, 0.80f }, { 160.0f,  5.0f, 1.30f },
    {  -85.0f, 20.0f, 1.00f }, {  20.0f,  5.0f, 1.15f },
    {  115.0f, 70.0f, 0.75f }, { -170.0f, 40.0f, 1.25f },
    {   45.0f, 20.0f, 1.00f }, { -60.0f, 50.0f, 0.85f },
    {  135.0f, -10.0f, 1.30f }, { -15.0f, 10.0f, 1.05f },
    {   90.0f, 45.0f, 0.90f }, { -110.0f, 70.0f, 0.80f },
    {  170.0f, 55.0f, 1.20f }, {    0.0f, 30.0f, 0.75f }
};

constexpr StepAnchor kHelixAnchors[] = {
    {    0.0f, -5.0f, 1.25f }, {  45.0f,  5.0f, 1.10f },
    {   90.0f, 15.0f, 0.90f }, { 135.0f, 25.0f, 0.75f },
    {  180.0f, 35.0f, 0.95f }, { -135.0f, 45.0f, 1.10f },
    {  -90.0f, 55.0f, 1.30f }, { -45.0f, 65.0f, 1.00f }
};

constexpr StepAnchor kStrobeAnchors[] = {
    { -80.0f, -10.0f, 0.85f }, { 80.0f, -10.0f, 0.85f },
    { -80.0f,  45.0f, 1.20f }, { 80.0f,  45.0f, 1.20f }
};

constexpr StepAnchor kDoubleTapAnchors[] = {
    { -70.0f, -5.0f, 0.95f }, {  70.0f, -5.0f, 0.95f },
    { -150.0f, 20.0f, 1.20f }, { 150.0f, 20.0f, 1.20f },
    { -70.0f, 65.0f, 0.80f }, {  70.0f, 65.0f, 0.80f },
    {   0.0f, 20.0f, 1.05f }, { 180.0f, 35.0f, 1.30f }
};

constexpr unsigned char kStrobeSequence[] = {
    0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3
};

constexpr unsigned char kDoubleTapSequence[] = {
    0, 1, 0, 1, 2, 3, 2, 3, 4, 5, 4, 5, 6, 7, 6, 7
};

StepPattern getStepPattern (int motionIndex) noexcept
{
    switch (static_cast<Motion> (motionIndex))
    {
        case Motion::StepCorners:
            return { kCornerAnchors, 8, nullptr, 8, 0.12f };
        case Motion::StepLeftRight:
            return { kLeftRightSnapAnchors, 8, nullptr, 8, 0.12f };
        case Motion::StepHeights:
            return { kHeightAnchors, 8, nullptr, 8, 0.12f };
        case Motion::StepTeleport:
            return { kTeleportAnchors, 16, nullptr, 16, 0.12f };
        case Motion::StepHelix:
            return { kHelixAnchors, 8, nullptr, 8, 0.12f };
        case Motion::StepStrobe:
            return { kStrobeAnchors, 4, kStrobeSequence, 16, 0.10f };
        case Motion::StepDoubleTap:
            return { kDoubleTapAnchors, 8, kDoubleTapSequence, 16, 0.10f };
        default:
            return {};
    }
}

SpatialPosition evaluateSteppedMotion (int motionIndex,
                                       float t,
                                       float depth,
                                       const SpatialPosition& base) noexcept
{
    const auto pattern = getStepPattern (motionIndex);
    if (pattern.anchors == nullptr || pattern.stepCount <= 0)
        return base;

    const auto position = t * (float) pattern.stepCount;
    const auto floored = std::floor (position);
    const auto currentSlot = ((int) floored % pattern.stepCount + pattern.stepCount)
                           % pattern.stepCount;
    const auto previousSlot = (currentSlot + pattern.stepCount - 1) % pattern.stepCount;
    const auto fraction = position - floored;

    const auto anchorForSlot = [&pattern] (int slot)
    {
        const auto anchorIndex = pattern.sequence != nullptr ? pattern.sequence[slot] : slot;
        return pattern.anchors[anchorIndex];
    };

    const auto toPosition = [&] (const StepAnchor& anchor)
    {
        return finish (base.azimuthDeg + anchor.azimuthOffset * depth,
                       base.elevationDeg + anchor.elevationOffset * depth,
                       base.distanceM * (1.0f + (anchor.distanceScale - 1.0f) * depth));
    };

    const auto from = toPosition (anchorForSlot (previousSlot));
    const auto to = toPosition (anchorForSlot (currentSlot));

    // Hold the current anchor for most of the step, then make a short
    // smoothstep-powered snap into the next anchor. The snap lasts about 10-12%
    // of one step, so it reads as a jump, not as a sweeping orbit.
    const auto easeRaw = clamp01 (fraction / pattern.transitionFraction);
    const auto eased = easeRaw * easeRaw * (3.0f - 2.0f * easeRaw);
    const auto azDelta = wrapAzimuth (to.azimuthDeg - from.azimuthDeg);

    return finish (from.azimuthDeg + azDelta * eased,
                   from.elevationDeg + (to.elevationDeg - from.elevationDeg) * eased,
                   from.distanceM + (to.distanceM - from.distanceM) * eased);
}

} // namespace

// Shape-preserving cubic interpolation. Zero slope at holds, turns and the
// loop seam. A harmonic mean keeps through-points moving without overshoot.
static SpatialPosition evaluatePhrase (const Phrase& f, float phase, float amount,
                                       const SpatialPosition& base) noexcept
{
    const float t = wrapUnit (phase) * 16.f;
    const Cue start {0,0,0,0}, end {16,0,0,0};
    int i = 0;
    while (i < 5 && f.cues[i].time < t) ++i;
    const auto& a = i == 0 ? start : f.cues[i-1];
    const auto& b = i == 5 ? end : f.cues[i];
    const auto& prev = i < 2 ? start : f.cues[i-2];
    const auto& next = i >= 4 ? end : f.cues[i+1];
    const float h = b.time - a.time;
    const float u = (t - a.time) / h;
    const auto slope = [] (float x, float y)
    {
        return x*y <= 0.f ? 0.f : 2.f*x*y/(x+y);
    };
    auto interpolate = [&] (float Cue::*field)
    {
        const float delta = b.*field - a.*field;
        const float left = i == 0 ? 0.f : slope ((a.*field-prev.*field)/(a.time-prev.time), delta/h);
        const float right = i == 5 ? 0.f : slope (delta/h, (next.*field-b.*field)/(next.time-b.time));
        return clamp01 (amount) * (a.*field + u*u*(3-2*u)*delta
            + h*u*(1-u)*((1-u)*left-u*right));
    };
    return finish (base.azimuthDeg + f.direction * interpolate (&Cue::az),
                   base.elevationDeg + interpolate (&Cue::el),
                   base.distanceM + .01f * interpolate (&Cue::cm));
}

const char* getMotionName (int motionIndex) noexcept
{
    if (motionIndex >= kMotionCount && motionIndex < kMotionCount + phraseCount)
        return phrases[motionIndex-kMotionCount].name;
    static const char* const names[] = {
        "OFF - MANUAL",
        "ORBIT",
        "FIGURE EIGHT",
        "LEFT / RIGHT",
        "FRONT / BACK OVERHEAD",
        "ELEVATION RIDE",
        "OVERHEAD ORBIT",
        "SPIRAL",
        "DIAGONAL SWEEP",
        "RANDOM DRIFT",
        "WIDE SWING",
        "CORNER JUMPS",
        "LEFT / RIGHT SNAP",
        "TOP / DOWN SNAP",
        "TELEPORT",
        "STAIR HELIX",
        "STROBE",
        "DOUBLE-TAP FLASH"
    };
    if (motionIndex < 0 || motionIndex >= kMotionCount)
        return names[0];
    return names[motionIndex];
}

const char* getMotionDescription (int motionIndex) noexcept
{
    if (motionIndex >= kMotionCount && motionIndex < kMotionCount + phraseCount)
        return phrases[motionIndex-kMotionCount].note;
    static const char* const descriptions[] = {
        "No automatic movement - use the main controls.",
        "A full turn around the listening position with a gentle height and distance bob.",
        "A sideways figure of eight with a vertical figure of eight layered on top.",
        "A smooth, tempo-locked pendulum between left and right.",
        "Front to back over the top of the listener, then back again.",
        "Rise towards the ceiling and return to the base elevation.",
        "A wide circular orbit high above the listener.",
        "Two turns per cycle while climbing and dipping in distance.",
        "Azimuth and elevation move a quarter-cycle apart for an elliptical sweep.",
        "A looping, non-repeating-looking wander built from three harmonics.",
        "A broad swing with counter-rotating height and distance movement.",
        "Tempo-locked jumps through opposing corners, heights and the rear.",
        "Alternating side snaps with quick height and distance flips.",
        "Rapid jumps between floor-level and overhead positions.",
        "Sixteen deterministic random-looking jumps around the listener.",
        "Eight discrete jumps climbing around a clockwise helical staircase.",
        "Fast left/right flashes between two heights and two distances.",
        "Paired flickers: each position pair repeats before jumping to the next pair."
    };
    if (motionIndex < 0 || motionIndex >= kMotionCount)
        return descriptions[0];
    return descriptions[motionIndex];
}

const char* getCycleName (int cycleChoiceIndex) noexcept
{
    static const char* const names[kCycleChoiceCount] = {
        "1 BAR", "2 BARS", "4 BARS", "8 BARS", "16 BARS"
    };
    if (cycleChoiceIndex < 0 || cycleChoiceIndex >= kCycleChoiceCount)
        return names[2];
    return names[cycleChoiceIndex];
}

SpatialPosition evaluateMotion (int motionIndex,
                                float phase01,
                                float depth01,
                                const SpatialPosition& base) noexcept
{
    if (motionIndex >= kMotionCount && motionIndex < kMotionCount + phraseCount)
        return evaluatePhrase (phrases[motionIndex-kMotionCount], phase01, depth01, base);
    if (motionIndex <= static_cast<int> (Motion::Off) || motionIndex >= kMotionCount)
        return base;

    const auto t = phase01 - std::floor (phase01);
    const auto d = clamp01 (depth01);
    const auto range = kMaxDistance - kMinDistance;
    auto az = base.azimuthDeg;
    auto el = base.elevationDeg;
    auto dist = base.distanceM;

    if (motionIndex >= static_cast<int> (Motion::StepCorners)
        && motionIndex <= static_cast<int> (Motion::StepDoubleTap))
        return evaluateSteppedMotion (motionIndex, t, d, base);

    switch (static_cast<Motion> (motionIndex))
    {
        case Motion::Orbit:
            az = base.azimuthDeg + 360.0f * t;
            el = base.elevationDeg + 25.0f * d * sinTurns (t, 2.0f, 0.05f);
            dist = base.distanceM + 0.13f * range * d * sinTurns (t, 1.0f, 0.12f);
            break;

        case Motion::FigureEight:
            az = base.azimuthDeg + 85.0f * d * sinTurns (t, 1.0f);
            el = base.elevationDeg + 35.0f * d * sinTurns (t, 2.0f);
            dist = base.distanceM + 0.08f * range * d * sinTurns (t, 1.0f, 0.25f);
            break;

        case Motion::LeftRight:
            az = base.azimuthDeg + 80.0f * d * sinTurns (t, 1.0f);
            el = base.elevationDeg + 8.0f * d * sinTurns (t, 2.0f, 0.25f);
            dist = base.distanceM + 0.05f * range * d * sinTurns (t, 1.0f, 0.25f);
            break;

        case Motion::FrontBack:
        {
            // Move along a great circle through the zenith. At the very top the
            // azimuth is undefined, which lets the direction emerge on the far
            // side with no audible jump even though the numerical azimuth flips.
            // t=0 is front, t=0.25 zenith, t=0.5 rear, t=0.75 zenith,
            // and t=1 is front again.
            const auto horizon = std::cos (kTwoPi * t);
            const auto height = std::abs (std::sin (kTwoPi * t));
            const auto baseAz = base.azimuthDeg * kDegToRad;
            Vec3 v;
            v.x = std::sin (baseAz) * horizon;
            v.y = std::cos (baseAz) * horizon;
            v.z = height;
            const auto dir = anglesFromDirection (v, base.distanceM);
            az = dir.azimuthDeg + 12.0f * d * sinTurns (t, 2.0f, 0.1f);
            el = dir.elevationDeg;
            dist = base.distanceM - 0.16f * range * d * std::cos (kTwoPi * 2.0f * t);
            break;
        }

        case Motion::ElevationRide:
        {
            const auto rise = 0.5f - 0.5f * std::cos (kTwoPi * t);
            el = base.elevationDeg + (kMaxElevation - base.elevationDeg) * d * rise;
            dist = base.distanceM - 0.18f * d * rise * (base.distanceM - kMinDistance);
            break;
        }

        case Motion::OverheadOrbit:
            az = base.azimuthDeg + 360.0f * t;
            el = 55.0f + 25.0f * d * sinTurns (t, 2.0f, 0.25f);
            dist = base.distanceM + 0.12f * range * d * sinTurns (t, 1.0f, 0.5f);
            break;

        case Motion::Spiral:
        {
            const auto rise = 0.5f - 0.5f * std::cos (kTwoPi * t);
            az = base.azimuthDeg + 720.0f * t;
            el = base.elevationDeg + (kMaxElevation - base.elevationDeg) * d * rise;
            dist = base.distanceM + 0.20f * range * d * std::cos (kTwoPi * t);
            break;
        }

        case Motion::DiagonalSweep:
            az = base.azimuthDeg + 70.0f * d * sinTurns (t, 1.0f);
            el = base.elevationDeg + 45.0f * d * cos (kTwoPi * t);
            dist = base.distanceM + 0.05f * range * d * sinTurns (t, 2.0f, 0.25f);
            break;

        case Motion::RandomDrift:
        {
            const auto azShape = 0.55f * sinTurns (t, 1.0f, 0.048f)
                               + 0.30f * sinTurns (t, 2.0f, 0.27f)
                               + 0.15f * sinTurns (t, 3.0f, 0.65f);
            const auto elShape = 0.60f * sinTurns (t, 2.0f, 0.14f)
                               + 0.30f * sinTurns (t, 3.0f, 0.38f)
                               + 0.10f * sinTurns (t, 1.0f, 0.80f);
            const auto distShape = 0.60f * sinTurns (t, 1.0f, 0.33f)
                                 + 0.30f * sinTurns (t, 2.0f, 0.67f)
                                 + 0.10f * sinTurns (t, 3.0f, 0.03f);
            az = base.azimuthDeg + 68.0f * d * azShape;
            el = base.elevationDeg + 30.0f * d * elShape;
            dist = base.distanceM + 0.20f * range * d * distShape;
            break;
        }

        case Motion::WideSwing:
            az = base.azimuthDeg + 110.0f * d * sinTurns (t, 1.0f);
            el = base.elevationDeg + 22.0f * d * sinTurns (t, 2.0f, 0.25f);
            dist = base.distanceM + 0.20f * range * d * cos (kTwoPi * t);
            break;

        case Motion::Off:
        case Motion::Count:
        default:
            return base;
    }

    return finish (az, el, dist);
}

float motionPhaseFromPpq (double ppqPosition, int cycleBars) noexcept
{
    const auto bars = std::max (1, cycleBars);
    return wrapUnit (ppqPosition / (4.0 * (double) bars));
}

} // namespace atmos
