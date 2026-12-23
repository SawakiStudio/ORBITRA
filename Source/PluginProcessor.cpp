#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

namespace
{
constexpr int kControlChunkSamples = 16;

float decibelsToGain (float db) noexcept
{
    return std::pow (10.0f, db / 20.0f);
}

float stereoHalfWidthFor (float size01) noexcept
{
    // Stereo tracks keep a real left/right shape even when SIZE is at 0%.
    // SIZE opens the shape from +/-12 degrees up to +/-45 degrees.
    return 12.0f + 33.0f * atmos::clamp01 (size01);
}

/** Removes bypassed speaker channels from a panning vector while keeping the
    remaining object energy normalized. When all original energy was on a
    bypassed speaker (for example the centre speaker for a centred object),
    energy is spread to the nearest available speakers instead of going silent.
*/
void applyChannelBypass (std::array<float, atmos::kSpeakerCount>& gains,
                         atmos::OutputLayout layout,
                         unsigned bypassMask,
                         float azimuthDeg,
                         float elevationDeg) noexcept
{
    using namespace atmos;
    if (bypassMask == 0)
        return;

    const auto layoutIndex = (int) layout;
    const auto& info = getLayoutInfo (layoutIndex);
    bool anySpatialBypassed = false;
    for (int channel = 0; channel < info.numChannels; ++channel)
        if (channel != kLfeChannel && (bypassMask & (1u << channel)) != 0)
        {
            anySpatialBypassed = true;
            break;
        }
    if (! anySpatialBypassed)
        return;

    float remainingEnergy = 0.0f;
    for (int channel = 0; channel < info.numChannels; ++channel)
    {
        if (channel == kLfeChannel || (bypassMask & (1u << channel)) != 0)
        {
            gains[(size_t) channel] = 0.0f;
            continue;
        }
        remainingEnergy += gains[(size_t) channel] * gains[(size_t) channel];
    }

    if (remainingEnergy > 1.0e-7f)
    {
        const auto inv = 1.0f / std::sqrt (remainingEnergy);
        for (int channel = 0; channel < info.numChannels; ++channel)
            gains[(size_t) channel] *= inv;
        return;
    }

    // The requested direction had energy only on bypassed speakers. Refill
    // the remaining speakers using an angular-proximity fallback.
    const auto target = directionFromAngles (azimuthDeg,
                                             clampValue (elevationDeg,
                                                         kMinElevation, kMaxElevation));
    const auto& speakerTable = getSpeakerTable();
    float weightEnergy = 0.0f;
    int available = 0;
    for (int channel = 0; channel < info.numChannels; ++channel)
    {
        if (channel == kLfeChannel || (bypassMask & (1u << channel)) != 0)
            continue;
        const auto speakerType = info.speakerTypes[(size_t) channel];
        if (speakerType < 0 || ! speakerTable[(size_t) speakerType].spatial)
            continue;
        const auto& speaker = speakerTable[(size_t) speakerType];
        const auto direction = directionFromAngles (speaker.azimuthDeg, speaker.elevationDeg);
        const auto dot = clampValue (target.x * direction.x + target.y * direction.y
                                         + target.z * direction.z, 0.0f, 1.0f);
        const auto weight = std::pow (dot, 8.0f);
        gains[(size_t) channel] = weight;
        weightEnergy += weight * weight;
        ++available;
    }

    if (available == 0)
    {
        gains.fill (0.0f);
        return;
    }
    if (weightEnergy < 1.0e-12f)
    {
        const auto equal = 1.0f / std::sqrt ((float) available);
        for (int channel = 0; channel < info.numChannels; ++channel)
            if (channel != kLfeChannel && (bypassMask & (1u << channel)) == 0)
                gains[(size_t) channel] = equal;
        return;
    }

    const auto inv = 1.0f / std::sqrt (weightEnergy);
    for (int channel = 0; channel < info.numChannels; ++channel)
        gains[(size_t) channel] *= inv;
}

template <typename Smoothed>
void advanceSmoothed (Smoothed& smoothed, int numSamples) noexcept
{
    for (int i = 0; i < numSamples; ++i)
        (void) smoothed.getNextValue();
}

juce::String formatSignedDegrees (float value)
{
    return (value > 0.0f ? "+" : "") + juce::String (juce::roundToInt (value))
         + juce::String::fromUTF8 ("\u00b0");
}

juce::AudioChannelSet channelSetForOutputLayout (atmos::OutputLayout layout)
{
    switch (layout)
    {
        case atmos::OutputLayout::Binaural:    return juce::AudioChannelSet::stereo();
        case atmos::OutputLayout::SevenOneFour: return juce::AudioChannelSet::create7point1point4();
        case atmos::OutputLayout::SevenOneTwo:  return juce::AudioChannelSet::create7point1point2();
        case atmos::OutputLayout::FiveOneFour:  return juce::AudioChannelSet::create5point1point4();
        case atmos::OutputLayout::FiveOneTwo:   return juce::AudioChannelSet::create5point1point2();
        case atmos::OutputLayout::SevenOne:     return juce::AudioChannelSet::create7point1();
        case atmos::OutputLayout::FiveOne:      return juce::AudioChannelSet::create5point1();
        case atmos::OutputLayout::Count:
        default:                                return {};
    }
}

int layoutIndexForChannelSet (const juce::AudioChannelSet& set)
{
    for (int index = 0; index < atmos::kLayoutCount; ++index)
        if (set == channelSetForOutputLayout ((atmos::OutputLayout) index))
            return index;
    return -1;
}
} // namespace

AtmosPannerAudioProcessor::AtmosPannerAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ATMOS_PANNER_PARAMS", createParameterLayout())
{
    currentPresetIndex.store (0);
}

juce::AudioProcessorValueTreeState::ParameterLayout
AtmosPannerAudioProcessor::createParameterLayout()
{
    using namespace atmos;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const auto angleAttributes = juce::AudioParameterFloatAttributes()
        .withLabel ("deg")
        .withStringFromValueFunction ([] (float value, int)
        {
            return formatSignedDegrees (value);
        });

    const auto degreeRange = [] (float lo, float hi)
    {
        return juce::NormalisableRange<float> (lo, hi, 0.01f);
    };

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { paramIds::azimuth, 1 },
        "Azimuth",
        degreeRange (ranges::azimuthMin, ranges::azimuthMax),
        defaults::azimuth,
        angleAttributes));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { paramIds::elevation, 1 },
        "Elevation",
        degreeRange (ranges::elevationMin, ranges::elevationMax),
        defaults::elevation,
        angleAttributes));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { paramIds::distance, 1 },
        "Distance",
        juce::NormalisableRange<float> (ranges::distanceMin, ranges::distanceMax, 0.001f),
        defaults::distance,
        juce::AudioParameterFloatAttributes()
            .withLabel ("m")
            .withStringFromValueFunction ([] (float value, int)
            {
                return juce::String (value, 2) + " m";
            })));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { paramIds::size, 1 },
        "Size",
        degreeRange (ranges::sizeMin, ranges::sizeMax),
        defaults::size,
        juce::AudioParameterFloatAttributes()
            .withLabel ("%")
            .withStringFromValueFunction ([] (float value, int)
            {
                return juce::String (juce::roundToInt (value)) + "%";
            })));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { paramIds::gain, 1 },
        "Gain",
        degreeRange (ranges::gainMin, ranges::gainMax),
        defaults::gain,
        juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction ([] (float value, int)
            {
                return (value > 0.0f ? "+" : "") + juce::String (value, 1) + " dB";
            })));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { paramIds::room, 1 },
        "Room",
        degreeRange (ranges::roomMin, ranges::roomMax),
        defaults::room,
        juce::AudioParameterFloatAttributes()
            .withLabel ("%")
            .withStringFromValueFunction ([] (float value, int)
            {
                return juce::String (juce::roundToInt (value)) + "%";
            })));

    juce::StringArray motionChoices;
    for (int i = 0; i < kMotionCount; ++i)
        motionChoices.add (getMotionName (i));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { paramIds::motion, 1 },
        "Motion",
        motionChoices,
        defaults::motion));

    juce::StringArray cycleChoices;
    for (int i = 0; i < kCycleChoiceCount; ++i)
        cycleChoices.add (juce::String (kCycleBars[i]) + (kCycleBars[i] == 1 ? " bar" : " bars"));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { paramIds::cycle, 1 },
        "Cycle",
        cycleChoices,
        defaults::cycle));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { paramIds::depth, 1 },
        "Depth",
        degreeRange (ranges::depthMin, ranges::depthMax),
        defaults::depth,
        juce::AudioParameterFloatAttributes()
            .withLabel ("%")
            .withStringFromValueFunction ([] (float value, int)
            {
                return juce::String (juce::roundToInt (value)) + "%";
            })));

    // Per-output-channel bypass. These are routing-style switches: they are
    // saved with the project/state but factory presets leave them untouched so
    // a speaker exclusion survives preset changes.
    for (int channel = 0; channel < atmos::kSpeakerCount; ++channel)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { paramIds::channelBypassIds[channel], 1 },
            "Bypass Ch " + juce::String (channel + 1),
            false));
    }

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "objectMode", 2 }, "Object Dry Through", false,
        juce::AudioParameterBoolAttributes().withAutomatable (false)));
    const char* names[] { "Object Left-Right", "Object Front-Back", "Object Height" };
    for (int i = 0; i < 3; ++i)
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { atmos::objectAxes[i], 2 }, names[i],
            juce::NormalisableRange<float> (i == 2 ? 0.f : -1.f, 1.f, .001f), i == 1 ? .8f : 0.f));

    juce::StringArray phraseChoices { "Use Motion" };
    for (const auto& f : phrases) phraseChoices.add (f.name);
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "phrase", 3 }, "Phrase", phraseChoices, 0));
    return layout;
}

float AtmosPannerAudioProcessor::readParameter (const char* id) const noexcept
{
    if (const auto* value = apvts.getRawParameterValue (id))
        return value->load (std::memory_order_relaxed);
    return 0.0f;
}

bool AtmosPannerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();

    const auto inputAllowed = input == juce::AudioChannelSet::mono()
                           || layoutIndexForChannelSet (input) >= 0;
    const auto outputAllowed = layoutIndexForChannelSet (output) >= 0;
    return (inputAllowed && outputAllowed)
        || (input == juce::AudioChannelSet::mono() && output == input);
}

void AtmosPannerAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;

    const auto outputSet = getBus (false, 0) != nullptr
        ? getBus (false, 0)->getCurrentLayout()
        : juce::AudioChannelSet::stereo();
    activeOutputLayout = layoutIndexForChannelSet (outputSet);
    if (activeOutputLayout < 0)
        activeOutputLayout = (int) atmos::OutputLayout::Binaural;

    const auto layoutInfo = atmos::getLayoutInfo (activeOutputLayout);
    live.activeLayout.store (activeOutputLayout);
    live.activeOutputs.store (layoutInfo.numChannels);

    binaural.prepare (currentSampleRate);
    binauralSecondary.prepare (currentSampleRate);

    const auto initialise = [this] (auto& smoother, const char* id, double rampSeconds)
    {
        smoother.reset (currentSampleRate, rampSeconds);
        smoother.setCurrentAndTargetValue (readParameter (id));
    };

    initialise (smoothAzimuth,   atmos::paramIds::azimuth,   0.045);
    initialise (smoothElevation, atmos::paramIds::elevation, 0.045);
    initialise (smoothDistance,  atmos::paramIds::distance,  0.060);
    initialise (smoothSize,      atmos::paramIds::size,      0.050);
    initialise (smoothGainDb,    atmos::paramIds::gain,      0.030);
    initialise (smoothRoom,      atmos::paramIds::room,      0.060);
    initialise (smoothDepth,     atmos::paramIds::depth,     0.050);

    currentSpeakerGainLeft.fill (0.0f);
    currentSpeakerGainRight.fill (0.0f);
    blockPeaks.fill (0.0f);
    meterPeaks.fill (0.0f);
    fallbackSeconds = 0.0;
    live.stereoInput.store (getBus (true, 0) != nullptr
                                && getBus (true, 0)->getCurrentLayout().size() >= 2);

    for (auto& g : live.speakerGains)
        g.store (0.0f);
    for (auto& m : live.meter)
        m.store (0.0f);
    live.inputMeter.store (0.0f);
    live.azimuth.store (readParameter (atmos::paramIds::azimuth));
    live.elevation.store (readParameter (atmos::paramIds::elevation));
    live.distance.store (readParameter (atmos::paramIds::distance));
    live.size.store (readParameter (atmos::paramIds::size));
    live.phase.store (0.0f);

    refreshLatency();
}

void AtmosPannerAudioProcessor::refreshLatency()
{
    setLatencySamples (! objectMode() && atmos::layoutIsBinaural (activeOutputLayout)
                           ? binaural.getBaseLatencySamples()
                           : 0);
}

void AtmosPannerAudioProcessor::releaseResources()
{
}

void AtmosPannerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();
    auto inputBus = getBusBuffer (buffer, true, 0);
    auto outputBus = getBusBuffer (buffer, false, 0);
    const auto numInputChannels = inputBus.getNumChannels();
    const auto numOutputChannels = outputBus.getNumChannels();

    if (numSamples <= 0 || numOutputChannels < 1 || numInputChannels < 1)
        return;

    const bool binauralMode = atmos::layoutIsBinaural (activeOutputLayout);
    const bool speakerMode = ! binauralMode;
    const int layoutChannels = atmos::getLayoutInfo (activeOutputLayout).numChannels;
    const int activeChannels = juce::jmin (numOutputChannels, layoutChannels);
    if (activeChannels < 1)
        return;
    if (live.activeOutputs.load() != activeChannels)
        live.activeOutputs.store (activeChannels);

    const auto* inputLeft = inputBus.getReadPointer (0);
    const auto* inputRight = numInputChannels > 1 ? inputBus.getReadPointer (1) : nullptr;
    const bool stereoInput = inputRight != nullptr;
    if (live.stereoInput.load() != stereoInput)
        live.stereoInput.store (stereoInput);

    std::array<float*, 12> output {};
    for (int channel = 0; channel < activeChannels; ++channel)
        output[(size_t) channel] = outputBus.getWritePointer (channel);

    // ------------------------------------------------------------- DAW clock
    double hostPpq = 0.0;
    double hostSeconds = 0.0;
    double bpm = 120.0;
    bool hasHostPpq = false;
    bool hasHostSeconds = false;
    bool hostPlaying = false;

    if (auto* playHead = getPlayHead())
    {
        if (const auto position = playHead->getPosition())
        {
            if (const auto tempo = position->getBpm())
                if (std::isfinite (*tempo) && *tempo > 0.0)
                    bpm = *tempo;

            if (const auto ppq = position->getPpqPosition())
                if (std::isfinite (*ppq))
                {
                    hostPpq = *ppq;
                    hasHostPpq = true;
                }

            if (const auto seconds = position->getTimeInSeconds())
                if (std::isfinite (*seconds))
                {
                    hostSeconds = *seconds;
                    hasHostSeconds = true;
                }

            hostPlaying = position->getIsPlaying();
        }
    }

    const bool useSecondsClock = ! hasHostPpq;
    const double secondsBase = hasHostSeconds ? hostSeconds : fallbackSeconds;
    const double quartersPerSample = bpm / (60.0 * currentSampleRate);

    if (objectMode())
    {
        // In-place dry pass. No gain, room, channel exclusions or spatial DSP.
        auto peak = 0.f;
        for (int c = 0; c < activeChannels; ++c)
        {
            const auto v = inputBus.getMagnitude (c, 0, numSamples);
            live.meter[(size_t) c].store (v);
            peak = juce::jmax (peak, v);
        }
        live.inputMeter.store (peak);
        const int cycle = juce::jlimit (0, atmos::kCycleChoiceCount - 1,
                                        juce::roundToInt (readParameter ("cycle")));
        live.phase.store (atmos::motionPhaseFromPpq (hasHostPpq ? hostPpq : secondsBase * bpm / 60.,
                                                      atmos::kCycleBars[cycle]));
        live.clockFromHost.store (hasHostPpq);
        live.transportPlaying.store (hostPlaying && ! isNonRealtime());
        fallbackSeconds += (double) numSamples / currentSampleRate;
        ++audioTick;
        return;
    }
    // ---------------------------------------------------------- block targets
    smoothAzimuth.setTargetValue (readParameter (atmos::paramIds::azimuth));
    smoothElevation.setTargetValue (readParameter (atmos::paramIds::elevation));
    smoothDistance.setTargetValue (readParameter (atmos::paramIds::distance));
    smoothSize.setTargetValue (readParameter (atmos::paramIds::size));
    smoothGainDb.setTargetValue (readParameter (atmos::paramIds::gain));
    smoothRoom.setTargetValue (readParameter (atmos::paramIds::room));
    smoothDepth.setTargetValue (readParameter (atmos::paramIds::depth));

    const auto motionIndex = activeMotion();
    const auto cycleIndex = juce::jlimit (0, atmos::kCycleChoiceCount - 1,
                                          juce::roundToInt (readParameter (atmos::paramIds::cycle)));
    const auto cycleBars = atmos::kCycleBars[cycleIndex];

    unsigned bypassMask = 0;
    for (int channel = 0; channel < atmos::kSpeakerCount; ++channel)
        if (readParameter (atmos::paramIds::channelBypassIds[channel]) > 0.5f)
            bypassMask |= (1u << channel);

    blockPeaks.fill (0.0f);
    float inputPeak = 0.0f;
    atmos::SpatialPosition lastEffective { readParameter (atmos::paramIds::azimuth),
                                           readParameter (atmos::paramIds::elevation),
                                           readParameter (atmos::paramIds::distance) };
    float lastPhase = 0.0f;
    float lastSize = smoothSize.getCurrentValue();

    float monoChunk[kControlChunkSamples];
    float leftChunk[kControlChunkSamples];
    float rightChunk[kControlChunkSamples];

    for (int offset = 0; offset < numSamples; offset += kControlChunkSamples)
    {
        const auto chunkSamples = juce::jmin (kControlChunkSamples, numSamples - offset);

        ChunkControls control;
        control.azimuth = smoothAzimuth.getCurrentValue();
        control.elevation = smoothElevation.getCurrentValue();
        control.distance = smoothDistance.getCurrentValue();
        control.size = smoothSize.getCurrentValue();
        control.gainDb = smoothGainDb.getCurrentValue();
        control.room = smoothRoom.getCurrentValue();
        control.depth = smoothDepth.getCurrentValue();

        const auto ppqAtChunk = useSecondsClock
            ? (secondsBase + (double) offset / currentSampleRate) * bpm / 60.0
            : hostPpq + (double) offset * quartersPerSample;

        const auto phase = atmos::wrapUnit (ppqAtChunk / (4.0 * (double) cycleBars));
        const atmos::SpatialPosition base { control.azimuth, control.elevation, control.distance };
        const auto effective = atmos::evaluateMotion (motionIndex, phase,
                                                      control.depth * 0.01f, base);
        const auto gainLinear = decibelsToGain (control.gainDb);
        lastEffective = effective;
        lastPhase = phase;
        lastSize = control.size;

        // Copy this chunk to mono before touching the output: the host may pass
        // identical input and output buffer memory (in-place processing).
        for (int i = 0; i < chunkSamples; ++i)
        {
            const auto left = inputLeft[(size_t) offset + (size_t) i];
            if (stereoInput)
            {
                const auto right = inputRight[(size_t) offset + (size_t) i];
                leftChunk[i] = left;
                rightChunk[i] = right;
                monoChunk[i] = 0.5f * (left + right);
                inputPeak = juce::jmax (inputPeak,
                                        juce::jmax (std::abs (left), std::abs (right)));
            }
            else
            {
                leftChunk[i] = left;
                rightChunk[i] = 0.0f;
                monoChunk[i] = left;
                inputPeak = juce::jmax (inputPeak, std::abs (left));
            }
        }

        if (speakerMode)
        {
            const auto size01 = control.size * 0.01f;
            const auto halfWidth = stereoHalfWidthFor (size01);
            std::array<float, atmos::kSpeakerCount> gainsLeft {};
            std::array<float, atmos::kSpeakerCount> gainsRight {};

            if (stereoInput)
            {
                gainsLeft = vbap.computeGains ((atmos::OutputLayout) activeOutputLayout,
                                               effective.azimuthDeg - halfWidth,
                                               effective.elevationDeg, size01);
                gainsRight = vbap.computeGains ((atmos::OutputLayout) activeOutputLayout,
                                                effective.azimuthDeg + halfWidth,
                                                effective.elevationDeg, size01);
                applyChannelBypass (gainsLeft, (atmos::OutputLayout) activeOutputLayout,
                                    bypassMask, effective.azimuthDeg - halfWidth,
                                    effective.elevationDeg);
                applyChannelBypass (gainsRight, (atmos::OutputLayout) activeOutputLayout,
                                    bypassMask, effective.azimuthDeg + halfWidth,
                                    effective.elevationDeg);
            }
            else
            {
                gainsLeft = vbap.computeGains ((atmos::OutputLayout) activeOutputLayout,
                                               effective.azimuthDeg,
                                               effective.elevationDeg, size01);
                applyChannelBypass (gainsLeft, (atmos::OutputLayout) activeOutputLayout,
                                    bypassMask, effective.azimuthDeg,
                                    effective.elevationDeg);
            }

            const auto scale = atmos::distanceGainFor (effective.distanceM) * gainLinear;
            std::array<float, atmos::kSpeakerCount> targetLeft {};
            std::array<float, atmos::kSpeakerCount> targetRight {};
            std::array<float, atmos::kSpeakerCount> incrementLeft {};
            std::array<float, atmos::kSpeakerCount> incrementRight {};

            for (int channel = 0; channel < activeChannels; ++channel)
            {
                targetLeft[(size_t) channel] = channel == atmos::kLfeChannel
                    ? 0.0f
                    : gainsLeft[(size_t) channel] * scale;
                targetRight[(size_t) channel] = (! stereoInput || channel == atmos::kLfeChannel)
                    ? 0.0f
                    : gainsRight[(size_t) channel] * scale;
                incrementLeft[(size_t) channel] = (targetLeft[(size_t) channel]
                                                 - currentSpeakerGainLeft[(size_t) channel])
                                                 / (float) chunkSamples;
                incrementRight[(size_t) channel] = (targetRight[(size_t) channel]
                                                  - currentSpeakerGainRight[(size_t) channel])
                                                  / (float) chunkSamples;
            }

            for (int i = 0; i < chunkSamples; ++i)
            {
                const auto rampIndex = (float) (i + 1);
                for (int channel = 0; channel < activeChannels; ++channel)
                {
                    const auto gLeft = currentSpeakerGainLeft[(size_t) channel]
                                     + incrementLeft[(size_t) channel] * rampIndex;
                    const auto gRight = currentSpeakerGainRight[(size_t) channel]
                                      + incrementRight[(size_t) channel] * rampIndex;
                    const auto value = leftChunk[i] * gLeft + rightChunk[i] * gRight;
                    output[(size_t) channel][(size_t) offset + (size_t) i] = value;
                    blockPeaks[(size_t) channel] = juce::jmax (blockPeaks[(size_t) channel],
                                                               std::abs (value));
                }
            }

            currentSpeakerGainLeft = targetLeft;
            currentSpeakerGainRight = targetRight;
        }
        else
        {
            for (int i = 0; i < chunkSamples; ++i)
            {
                output[0][(size_t) offset + (size_t) i] = 0.0f;
                output[1][(size_t) offset + (size_t) i] = 0.0f;
            }

            const auto size01 = control.size * 0.01f;
            if (stereoInput)
            {
                // Preserve the stereo shape: L and R become two virtual objects
                // either side of the motion centre. They travel and jump as a pair.
                const auto halfWidth = stereoHalfWidthFor (size01);
                binaural.setControlBlock (effective.azimuthDeg - halfWidth,
                                          effective.elevationDeg, effective.distanceM,
                                          size01, control.room * 0.01f);
                binaural.process (leftChunk, output[0] + offset, output[1] + offset,
                                  chunkSamples);

                binauralSecondary.setControlBlock (effective.azimuthDeg + halfWidth,
                                                   effective.elevationDeg, effective.distanceM,
                                                   size01, control.room * 0.01f);
                binauralSecondary.process (rightChunk, output[0] + offset, output[1] + offset,
                                           chunkSamples);
            }
            else
            {
                binaural.setControlBlock (effective.azimuthDeg, effective.elevationDeg,
                                          effective.distanceM, size01,
                                          control.room * 0.01f);
                binaural.process (monoChunk, output[0] + offset, output[1] + offset,
                                  chunkSamples);
            }

            for (int i = 0; i < chunkSamples; ++i)
            {
                const auto left = (bypassMask & 1u) != 0
                    ? 0.0f
                    : output[0][(size_t) offset + (size_t) i] * gainLinear;
                const auto right = (bypassMask & 2u) != 0
                    ? 0.0f
                    : output[1][(size_t) offset + (size_t) i] * gainLinear;
                output[0][(size_t) offset + (size_t) i] = left;
                output[1][(size_t) offset + (size_t) i] = right;
                blockPeaks[0] = juce::jmax (blockPeaks[0], std::abs (left));
                blockPeaks[1] = juce::jmax (blockPeaks[1], std::abs (right));
            }

            for (auto& gain : currentSpeakerGainLeft)
                gain = 0.0f;
            for (auto& gain : currentSpeakerGainRight)
                gain = 0.0f;
        }

        advanceSmoothed (smoothAzimuth, chunkSamples);
        advanceSmoothed (smoothElevation, chunkSamples);
        advanceSmoothed (smoothDistance, chunkSamples);
        advanceSmoothed (smoothSize, chunkSamples);
        advanceSmoothed (smoothGainDb, chunkSamples);
        advanceSmoothed (smoothRoom, chunkSamples);
        advanceSmoothed (smoothDepth, chunkSamples);
    }

    fallbackSeconds += (double) numSamples / currentSampleRate;

    // -------------------------------------------------------------- metering
    for (int channel = 0; channel < atmos::kSpeakerCount; ++channel)
    {
        const auto peaked = channel < activeChannels ? blockPeaks[(size_t) channel] : 0.0f;
        meterPeaks[(size_t) channel] = juce::jmax (peaked,
                                                   meterPeaks[(size_t) channel] * 0.86f);
        live.meter[(size_t) channel].store (meterPeaks[(size_t) channel],
                                            std::memory_order_relaxed);
        auto visualGain = 0.0f;
        if (speakerMode)
        {
            const auto gLeft = currentSpeakerGainLeft[(size_t) channel];
            const auto gRight = currentSpeakerGainRight[(size_t) channel];
            visualGain = std::sqrt (gLeft * gLeft + gRight * gRight);
        }
        live.speakerGains[(size_t) channel].store (visualGain, std::memory_order_relaxed);
    }
    live.inputMeter.store (juce::jmax (inputPeak, live.inputMeter.load() * 0.88f),
                           std::memory_order_relaxed);
    live.azimuth.store (lastEffective.azimuthDeg, std::memory_order_relaxed);
    live.elevation.store (lastEffective.elevationDeg, std::memory_order_relaxed);
    live.distance.store (lastEffective.distanceM, std::memory_order_relaxed);
    live.size.store (lastSize, std::memory_order_relaxed);
    live.phase.store (lastPhase, std::memory_order_relaxed);
    live.clockFromHost.store (hasHostPpq);
    live.transportPlaying.store (hostPlaying);
}

void AtmosPannerAudioProcessor::applyPresetValues (const std::vector<atmos::PresetValue>& values)
{
    for (const auto& value : values)
    {
        auto* parameter = apvts.getParameter (value.id);
        if (parameter == nullptr)
            continue;

        const auto normalised = parameter->getNormalisableRange().convertTo0to1 (value.actualValue);
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (normalised);
        parameter->endChangeGesture();
        if (parameter->getParameterID() == "objectMode") refreshLatency();
    }
}

void AtmosPannerAudioProcessor::applyPreset (int presetIndex)
{
    const auto& presets = atmos::getFactoryPresets();
    if (presetIndex < 0 || presetIndex >= (int) presets.size())
        return;

    applyPresetValues (atmos::getPresetAsFullValues (presets[(size_t) presetIndex]));
    if (objectMode() || readParameter ("phrase") > 0.f)
    {
        const auto d = atmos::directionFromAngles (readParameter ("azimuth"), readParameter ("elevation"));
        const auto radius = atmos::clamp01 (readParameter ("distance") / 2.f);
        applyPresetValues ({{ "objectX", d.x * radius }, { "objectY", d.y * radius },
                            { "objectZ", d.z * radius }});
    }
    currentPresetIndex.store (presetIndex);
}

void AtmosPannerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetIndex", currentPresetIndex.load(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AtmosPannerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid() || state.getType() != apvts.state.getType())
        return;

    const auto storedPreset = (int) state.getProperty ("presetIndex", -1);
    if (!state.getChildWithProperty ("id", "phrase").isValid())
    {
        juce::ValueTree missing ("PARAM");
        missing.setProperty ("id", "phrase", nullptr);
        missing.setProperty ("value", 0.f, nullptr);
        state.addChild (missing, -1, nullptr);
    }
    apvts.replaceState (state);
    refreshLatency();

    const auto& presets = atmos::getFactoryPresets();
    currentPresetIndex.store (storedPreset >= 0 && storedPreset < (int) presets.size()
                                  ? storedPreset
                                  : -1);
}

juce::AudioProcessorEditor* AtmosPannerAudioProcessor::createEditor()
{
    return new AtmosPannerAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AtmosPannerAudioProcessor();
}
