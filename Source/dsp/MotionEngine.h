#pragma once

#include "SpatialMath.h"

namespace atmos
{
/** Plugin-side object movement patterns. The host's position (in quarter notes)
    drives these, so they follow tempo changes and stop with the transport.
*/
enum class Motion : int
{
    Off = 0,
    Orbit,
    FigureEight,
    LeftRight,
    FrontBack,
    ElevationRide,
    OverheadOrbit,
    Spiral,
    DiagonalSweep,
    RandomDrift,
    WideSwing,
    // Stepped "jump / flash" movements: hold a position, then snap quickly to
    // the next one. The host tempo still drives the step clock.
    StepCorners,
    StepLeftRight,
    StepHeights,
    StepTeleport,
    StepHelix,
    StepStrobe,
    StepDoubleTap,
    Count
};

constexpr int kMotionCount = static_cast<int> (Motion::Count);

const char* getMotionName (int motionIndex) noexcept;
const char* getMotionDescription (int motionIndex) noexcept;

constexpr int kCycleChoiceCount = 5;
constexpr int kCycleBars[kCycleChoiceCount] = { 1, 2, 4, 8, 16 };
const char* getCycleName (int cycleChoiceIndex) noexcept;

/** Evaluates a movement preset.

    @param phase01   position inside the cycle, 0 <= phase < 1
    @param depth01   movement amount, 0 .. 1
    @param base      the object position / motion centre from the main controls
*/
SpatialPosition evaluateMotion (int motionIndex,
                                float phase01,
                                float depth01,
                                const SpatialPosition& base) noexcept;

/** Converts a host PPQ position to the cyclic phase for a cycle length in bars.
    The current implementation assumes a 4/4 bar (4 quarter notes per bar).
*/
float motionPhaseFromPpq (double ppqPosition, int cycleBars) noexcept;

} // namespace atmos
