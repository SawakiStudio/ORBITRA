#include "BinauralRenderer.h"
#include <algorithm>
#include <cmath>

namespace atmos
{
namespace
{
constexpr float kBaseDelaySeconds = 0.0005f;
constexpr float kHeadRadiusMetres = 0.0875f;
constexpr float kSpeedOfSound = 343.0f;
constexpr float kShelfCutoffHz = 700.0f;

float dbToLinear (float db) noexcept
{
    return std::pow (10.0f, db / 20.0f);
}
} // namespace

void BinauralRenderer::PointRenderer::prepare (double newSampleRate, float delaySeconds)
{
    sampleRate = newSampleRate;
    baseDelaySamples = std::max (1.0f, delaySeconds * (float) sampleRate);

    // 8 ms at 192 kHz is 1536 samples, rounded up to a power of two.
    int wanted = 256;
    const auto needed = (int) std::ceil (sampleRate * 0.008);
    while (wanted < needed)
        wanted <<= 1;
    lineSize = wanted;
    lineMask = lineSize - 1;
    delayLineLeft.assign ((size_t) lineSize, 0.0f);
    delayLineRight.assign ((size_t) lineSize, 0.0f);
    shelfCoefficient = 1.0f - std::exp (-2.0f * kPi * kShelfCutoffHz / (float) sampleRate);
    reset();
}

void BinauralRenderer::PointRenderer::reset()
{
    std::fill (delayLineLeft.begin(), delayLineLeft.end(), 0.0f);
    std::fill (delayLineRight.begin(), delayLineRight.end(), 0.0f);
    writeIndex = 0;
    delayLeft = delayRight = baseDelaySamples;
    targetDelayLeft = targetDelayRight = baseDelaySamples;
    weight = targetWeight = 0.0f;
    lowGainLeft = lowGainRight = targetLowGainLeft = targetLowGainRight = 1.0f;
    highGainLeft = highGainRight = targetHighGainLeft = targetHighGainRight = 1.0f;
    shelfLowLeft = shelfLowRight = 0.0f;
}

void BinauralRenderer::PointRenderer::setTargets (float azimuthDeg,
                                                 float elevationDeg,
                                                 float newWeight) noexcept
{
    const auto dir = directionFromAngles (azimuthDeg,
                                          clampValue (elevationDeg, kMinElevation, kMaxElevation));
    const auto lateral = clampValue (dir.x, -1.0f, 1.0f); // sin(lateral angle)
    const auto lateralRadians = std::asin (lateral);

    // Woodworth-Schlosberg spherical-head ITD. The far ear is delayed by the
    // whole interaural time difference; the near ear keeps the base delay.
    const auto itdSeconds = (kHeadRadiusMetres / kSpeedOfSound)
                          * (lateralRadians + lateral);
    const auto itdSamples = std::max (0.0f, itdSeconds * (float) sampleRate);
    if (lateral > 0.0f) // source to the right: left ear is the far ear
    {
        targetDelayLeft = baseDelaySamples + itdSamples;
        targetDelayRight = baseDelaySamples;
    }
    else
    {
        targetDelayLeft = baseDelaySamples;
        targetDelayRight = baseDelaySamples + itdSamples;
    }

    const auto m = std::abs (lateral);
    const auto azRad = azimuthDeg * kDegToRad;
    const auto elRad = elevationDeg * kDegToRad;
    const auto elevationCueDb = 3.2f * std::sin (elRad) * std::sin (elRad);
    const auto rearAmount = std::max (0.0f, -std::cos (azRad)) * std::cos (elRad);
    const auto rearCueDb = -3.8f * rearAmount;
    const auto sharedCueDb = elevationCueDb + rearCueDb;

    // The ear on the far side receives both a broadband reduction and a
    // high-frequency shelf. The near ear keeps unity low/mid gain.
    const auto farBase = 1.0f - 0.26f * std::pow (m, 1.25f);
    const auto farShelfDb = -11.0f * std::pow (m, 1.25f);
    const auto nearBase = 1.0f;
    float baseLeft = nearBase, baseRight = nearBase;
    float shelfLeftDb = sharedCueDb, shelfRightDb = sharedCueDb;

    if (lateral > 0.0f) // source right => left is far
    {
        baseLeft = farBase;
        shelfLeftDb += farShelfDb;
    }
    else if (lateral < 0.0f)
    {
        baseRight = farBase;
        shelfRightDb += farShelfDb;
    }
    else
    {
        baseLeft = baseRight = 1.0f;
    }

    targetLowGainLeft = baseLeft;
    targetLowGainRight = baseRight;
    targetHighGainLeft = baseLeft * dbToLinear (shelfLeftDb);
    targetHighGainRight = baseRight * dbToLinear (shelfRightDb);
    targetWeight = clampValue (newWeight, 0.0f, 1.0f);
}

float BinauralRenderer::PointRenderer::readDelay (const std::vector<float>& line,
                                                  float delaySamples) const noexcept
{
    auto position = (float) writeIndex - std::max (0.0f, delaySamples);
    if (position < 0.0f)
        position += (float) lineSize;

    const auto i0 = ((int) std::floor (position)) & lineMask;
    const auto i1 = (i0 + 1) & lineMask;
    const auto frac = position - std::floor (position);
    return line[(size_t) i0] + (line[(size_t) i1] - line[(size_t) i0]) * frac;
}

void BinauralRenderer::PointRenderer::process (const float* mono,
                                                float* outLeft,
                                                float* outRight,
                                                int numSamples) noexcept
{
    if (numSamples <= 0)
        return;

    const auto invN = 1.0f / (float) numSamples;
    const auto dStepL = (targetDelayLeft - delayLeft) * invN;
    const auto dStepR = (targetDelayRight - delayRight) * invN;
    const auto wStep = (targetWeight - weight) * invN;
    const auto lowStepL = (targetLowGainLeft - lowGainLeft) * invN;
    const auto lowStepR = (targetLowGainRight - lowGainRight) * invN;
    const auto highStepL = (targetHighGainLeft - highGainLeft) * invN;
    const auto highStepR = (targetHighGainRight - highGainRight) * invN;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto x = mono[i];
        delayLineLeft[(size_t) writeIndex] = x;
        delayLineRight[(size_t) writeIndex] = x;

        const auto leftDelayed = readDelay (delayLineLeft, delayLeft);
        const auto rightDelayed = readDelay (delayLineRight, delayRight);

        shelfLowLeft += shelfCoefficient * (leftDelayed - shelfLowLeft);
        shelfLowRight += shelfCoefficient * (rightDelayed - shelfLowRight);

        const auto leftHigh = leftDelayed - shelfLowLeft;
        const auto rightHigh = rightDelayed - shelfLowRight;
        const auto yL = shelfLowLeft * lowGainLeft + leftHigh * highGainLeft;
        const auto yR = shelfLowRight * lowGainRight + rightHigh * highGainRight;

        outLeft[i] += yL * weight;
        outRight[i] += yR * weight;

        writeIndex = (writeIndex + 1) & lineMask;
        delayLeft += dStepL;
        delayRight += dStepR;
        weight += wStep;
        lowGainLeft += lowStepL;
        lowGainRight += lowStepR;
        highGainLeft += highStepL;
        highGainRight += highStepR;
    }

    delayLeft = targetDelayLeft;
    delayRight = targetDelayRight;
    weight = targetWeight;
    lowGainLeft = targetLowGainLeft;
    lowGainRight = targetLowGainRight;
    highGainLeft = targetHighGainLeft;
    highGainRight = targetHighGainRight;
}

void BinauralRenderer::prepare (double newSampleRate)
{
    sampleRate = std::max (8000.0, newSampleRate);
    baseDelaySeconds = kBaseDelaySeconds;
    for (auto& p : points)
        p.prepare (sampleRate, baseDelaySeconds);
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    reset();
    prepared = true;
}

void BinauralRenderer::reset()
{
    for (auto& p : points)
        p.reset();
    reverb.reset();
    airLowLeft = airLowRight = 0.0f;
    airCoefficient = targetAirCoefficient = 0.5f;
    wetAmount = targetWetAmount = 0.0f;
    distanceGain = 1.0f;
    spreadWeight = 0.0f;
}

int BinauralRenderer::getBaseLatencySamples() const noexcept
{
    return (int) std::lround (baseDelaySeconds * (float) sampleRate);
}

void BinauralRenderer::setControlBlock (float azimuthDeg,
                                        float elevationDeg,
                                        float distanceM,
                                        float size01,
                                        float room01) noexcept
{
    const auto size = clamp01 (size01);
    const auto room = clamp01 (room01);
    const auto dist = clampValue (distanceM, kMinDistance, kMaxDistance);
    const auto az = wrapAzimuth (azimuthDeg);
    const auto el = clampValue (elevationDeg, kMinElevation, kMaxElevation);

    // Coherent centre plus two decorrelated side images. The squared weights
    // sum to one, so SIZE changes width without changing the nominal level.
    const auto sideEnergy = 0.60f * size;
    spreadWeight = sideEnergy;
    const auto centreWeight = std::sqrt (std::max (0.0f, 1.0f - sideEnergy));
    const auto sideWeight = std::sqrt (sideEnergy * 0.5f);
    const auto spreadAz = 58.0f * size;
    const auto spreadEl = 18.0f * size;

    points[0].setTargets (az, el, centreWeight);
    points[1].setTargets (wrapAzimuth (az - spreadAz),
                          clampValue (el + spreadEl, kMinElevation, kMaxElevation),
                          sideWeight);
    points[2].setTargets (wrapAzimuth (az + spreadAz),
                          clampValue (el - spreadEl, kMinElevation, kMaxElevation),
                          sideWeight);

    const auto distanceNorm = clamp01 ((dist - kMinDistance) / (kMaxDistance - kMinDistance));
    distanceGain = 1.0f / std::max (1.0f, dist);

    // Air absorption only becomes significant in the far half of the range.
    const auto cutoff = 20000.0f * std::pow (0.32f, distanceNorm);
    targetAirCoefficient = 1.0f - std::exp (-2.0f * kPi * cutoff / (float) sampleRate);
    targetAirCoefficient = clampValue (targetAirCoefficient, 0.001f, 0.999f);

    // Wet amount rises with distance; ROOM sets the overall scale.
    targetWetAmount = room * (0.26f + 0.74f * distanceNorm) * 0.90f;

    juce::Reverb::Parameters rp;
    rp.roomSize = 0.34f + 0.46f * distanceNorm;
    rp.damping = 0.32f + 0.24f * distanceNorm;
    rp.wetLevel = 0.55f;
    rp.dryLevel = 0.0f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);
}

void BinauralRenderer::process (const float* mono,
                                float* outputLeft,
                                float* outputRight,
                                int numSamples) noexcept
{
    if (! prepared || numSamples <= 0)
        return;

    // Add the direct binaural output using the current control targets. The
    // point renderers ramp their own parameters across this chunk.
    for (auto& p : points)
        p.process (mono, outputLeft, outputRight, numSamples);

    // A compact Schroeder-style late field from JUCE's built-in Reverb. It is
    // deliberately fed the raw mono object; direction comes from the direct
    // HRTF path, while the room increases space and distance impression.
    float wetLeft[64], wetRight[64];
    jassert (numSamples <= (int) (sizeof (wetLeft) / sizeof (wetLeft[0])));
    for (int i = 0; i < numSamples; ++i)
        wetLeft[i] = wetRight[i] = mono[i];

    reverb.processStereo (wetLeft, wetRight, numSamples);

    const auto invN = 1.0f / (float) numSamples;
    const auto aStep = (targetAirCoefficient - airCoefficient) * invN;
    const auto wetStep = (targetWetAmount - wetAmount) * invN;

    for (int i = 0; i < numSamples; ++i)
    {
        airLowLeft += airCoefficient * (outputLeft[i] - airLowLeft);
        airLowRight += airCoefficient * (outputRight[i] - airLowRight);

        outputLeft[i] = airLowLeft * distanceGain + wetLeft[i] * wetAmount * distanceGain;
        outputRight[i] = airLowRight * distanceGain + wetRight[i] * wetAmount * distanceGain;

        airCoefficient += aStep;
        wetAmount += wetStep;
    }

    airCoefficient = targetAirCoefficient;
    wetAmount = targetWetAmount;
}

} // namespace atmos
