#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "FactoryPresets.h"
#include "dsp/ObjectMotion.h"
#include "dsp/BinauralRenderer.h"
#include "dsp/MotionEngine.h"
#include "dsp/VBAP.h"

#include <array>
#include <atomic>

class AtmosPannerAudioProcessor final : public juce::AudioProcessor
{
public:
    AtmosPannerAudioProcessor();
    ~AtmosPannerAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ORBITRA"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    /** Looks and feels for the editor. */
    juce::AudioProcessorValueTreeState apvts;

    /** Applies a factory preset through host-visible parameter changes. Call on
        the message thread. The preset index refers to getFactoryPresets().
    */
    void applyPreset (int presetIndex);
    void applyPresetValues (const std::vector<atmos::PresetValue>& values);
    int getCurrentPresetIndex() const noexcept { return currentPresetIndex.load(); }
    void setCurrentPresetIndex (int index) noexcept { currentPresetIndex.store (index); }

    /** Real-time values published for the editor. All fields are lock-free. */
    struct LiveValues
    {
        std::atomic<float> azimuth { 0.0f };
        std::atomic<float> elevation { 0.0f };
        std::atomic<float> distance { 1.2f };
        std::atomic<float> size { 12.0f };
        std::atomic<float> phase { 0.0f };
        std::atomic<float> inputMeter { 0.0f };
        std::array<std::atomic<float>, atmos::kSpeakerCount> speakerGains;
        std::array<std::atomic<float>, atmos::kSpeakerCount> meter;
        std::atomic<int> activeOutputs { 2 };
        /** atmos::OutputLayout index (0 = Binaural, 1 = 7.1.4, 2 = 7.1.2, ...). */
        std::atomic<int> activeLayout { 0 };
        std::atomic<bool> stereoInput { false };
        std::atomic<bool> clockFromHost { false };
        std::atomic<bool> transportPlaying { false };
        std::atomic<bool> editorTimerRunning { false };

        LiveValues()
        {
            for (auto& g : speakerGains)
                g.store (0.0f);
            for (auto& m : meter)
                m.store (0.0f);
        }
    };

    LiveValues live;
    // Keep the original Motion choice count so existing AU automation retains
    // its normalised values. A non-zero Phrase takes precedence.
    int activeMotion() const noexcept
    {
        const int phrase = juce::roundToInt (readParameter ("phrase"));
        return phrase > 0 ? atmos::kMotionCount + phrase - 1
                          : juce::roundToInt (readParameter ("motion"));
    }
    std::atomic<unsigned> audioTick { 0 };
    bool objectMode() const noexcept
    {
        return getTotalNumOutputChannels() == 1
            || (getTotalNumOutputChannels() == 2 && getTotalNumInputChannels() == 2
                && readParameter ("objectMode") > 0.5f);
    }

private:
    void refreshLatency();
    struct ChunkControls
    {
        float azimuth = 0.0f;
        float elevation = 0.0f;
        float distance = 1.2f;
        float size = 12.0f;
        float gainDb = -1.0f;
        float room = 16.0f;
        float depth = 100.0f;
    };

    float readParameter (const char* id) const noexcept;

    atmos::VBAP vbap;
    atmos::BinauralRenderer binaural;
    atmos::BinauralRenderer binauralSecondary;
    int activeOutputLayout = (int) atmos::OutputLayout::Binaural;
    double currentSampleRate = 48000.0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothAzimuth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothElevation;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothDistance;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothSize;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothGainDb;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothRoom;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothDepth;

    std::array<float, atmos::kSpeakerCount> currentSpeakerGainLeft {};
    std::array<float, atmos::kSpeakerCount> currentSpeakerGainRight {};
    std::array<float, atmos::kSpeakerCount> blockPeaks {};
    std::array<float, atmos::kSpeakerCount> meterPeaks {};
    double fallbackSeconds = 0.0;

    std::atomic<int> currentPresetIndex { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AtmosPannerAudioProcessor)
};
