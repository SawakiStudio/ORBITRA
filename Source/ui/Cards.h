#pragma once

#include "PluginProcessor.h"
#include "ui/AtmosLookAndFeel.h"

#include <functional>
#include <memory>

namespace atmos::ui
{
/** Shows the effective, live object position (including any automation) in
    three large readouts, plus the motion centre when automation is engaged.
*/
class PositionCard final : public juce::Component
{
public:
    explicit PositionCard (AtmosPannerAudioProcessor&);
    void paint (juce::Graphics&) override;
    void refresh() { repaint(); }

private:
    AtmosPannerAudioProcessor& audioProcessor;
};

/** One rotary parameter with a value readout. The rotary gesture and host
    automation sharing are handled by a JUCE SliderAttachment.
*/
class LabeledKnob final : public juce::Component
{
public:
    LabeledKnob (AtmosPannerAudioProcessor&, const char* parameterId,
                 const juce::String& name, std::function<juce::String (float)> formatter);

    void resized() override;
    void refresh();
    void setBinauralOnly (bool shouldBeBinauralOnly) { binauralOnly = shouldBeBinauralOnly; }
    int getPreferredHeight() const noexcept { return 120; }

private:
    AtmosPannerAudioProcessor& audioProcessor;
    std::function<juce::String (float)> formatValue;
    juce::Slider slider;
    juce::Label nameLabel;
    juce::Label valueLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    bool binauralOnly = false;
    bool lastActiveState = true;

    void updateValueLabel();
    void updateActiveState();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LabeledKnob)
};

class ObjectCard final : public juce::Component
{
public:
    explicit ObjectCard (AtmosPannerAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    std::unique_ptr<LabeledKnob> distanceKnob;
    std::unique_ptr<LabeledKnob> sizeKnob;
    std::unique_ptr<LabeledKnob> gainKnob;
    std::unique_ptr<LabeledKnob> roomKnob;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ObjectCard)
};

class AutomationCard final : public juce::Component
{
public:
    explicit AutomationCard (AtmosPannerAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    AtmosPannerAudioProcessor& audioProcessor;
    juce::ComboBox motionCombo;
    juce::ComboBox cycleCombo;
    juce::Slider depthSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cycleAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> depthAttachment;

    juce::String buildCentreCaption() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutomationCard)
};

/** A level display that switches automatically between a stereo L/R strip and
    twelve vertical surround channel meters. The channel-name chips beneath
    the meters are per-channel bypass toggles.
*/
class ChannelBypassButton final : public juce::TextButton
{
public:
    ChannelBypassButton();
    void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted,
                      bool shouldDrawButtonAsDown) override;
};

class MeterStrip final : public juce::Component
{
public:
    explicit MeterStrip (AtmosPannerAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    AtmosPannerAudioProcessor& audioProcessor;
    std::array<std::unique_ptr<ChannelBypassButton>, kSpeakerCount> bypassButtons;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>,
               kSpeakerCount> bypassAttachments;
    int displayedLayout = -1;

    void updateBypassButtons (int layout);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeterStrip)
};
} // namespace atmos::ui
