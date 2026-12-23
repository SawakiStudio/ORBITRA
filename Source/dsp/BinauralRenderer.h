#pragma once

#include "SpatialMath.h"
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <vector>

namespace atmos
{
/** Algorithmic binaural object renderer.

    It models a spherical head using a Woodworth ITD, frequency-dependent
    interaural level difference, elevated/rear spectral colouring, distance
    attenuation/air absorption, and a small late-reverberation bed. Object size
    is rendered as three uncorrelated virtual sources around the main direction.

    The model is deliberately lightweight and deterministic; it is not a
    measured HRTF or a Dolby renderer.
*/
class BinauralRenderer
{
public:
    void prepare (double sampleRate);
    void reset();

    /** Updates the object controls. Call once per small processing chunk. */
    void setControlBlock (float azimuthDeg,
                          float elevationDeg,
                          float distanceM,
                          float size01,
                          float room01) noexcept;

    /** Adds the binaural object to the output buffers. The outputs are not cleared.
        numSamples should normally be <= 32 so control changes are tracked closely.
    */
    void process (const float* mono, float* outputLeft, float* outputRight,
                  int numSamples) noexcept;

    int getBaseLatencySamples() const noexcept;

    float getDistanceGain() const noexcept { return distanceGain; }
    float getSpreadWeight() const noexcept { return spreadWeight; }

private:
    struct PointRenderer
    {
        void prepare (double newSampleRate, float baseDelaySeconds);
        void reset();
        void setTargets (float azimuthDeg, float elevationDeg, float targetWeight) noexcept;
        void process (const float* mono, float* outLeft, float* outRight, int numSamples) noexcept;

        double sampleRate = 48000.0;
        float baseDelaySamples = 24.0f;
        float shelfCoefficient = 0.09f;

        std::vector<float> delayLineLeft, delayLineRight;
        int lineSize = 256;
        int lineMask = 255;
        int writeIndex = 0;

        float delayLeft = 24.0f, delayRight = 24.0f;
        float targetDelayLeft = 24.0f, targetDelayRight = 24.0f;
        float weight = 0.0f, targetWeight = 0.0f;
        float lowGainLeft = 1.0f, lowGainRight = 1.0f;
        float targetLowGainLeft = 1.0f, targetLowGainRight = 1.0f;
        float highGainLeft = 1.0f, highGainRight = 1.0f;
        float targetHighGainLeft = 1.0f, targetHighGainRight = 1.0f;

        float shelfLowLeft = 0.0f, shelfLowRight = 0.0f;

        float readDelay (const std::vector<float>& line, float delaySamples) const noexcept;
    };

    std::array<PointRenderer, 3> points;
    juce::Reverb reverb;
    double sampleRate = 48000.0;
    float baseDelaySeconds = 0.0005f;
    float targetAirCoefficient = 0.5f;
    float airCoefficient = 0.5f;
    float airLowLeft = 0.0f, airLowRight = 0.0f;
    float distanceGain = 1.0f;
    float targetWetAmount = 0.0f;
    float wetAmount = 0.0f;
    float spreadWeight = 0.0f;
    bool prepared = false;
};

} // namespace atmos
