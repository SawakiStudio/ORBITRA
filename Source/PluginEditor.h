#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "ui/AtmosLookAndFeel.h"
#include "ui/Cards.h"
#include "ui/ObjectView.h"
#include "ui/PannerStage.h"

#include <memory>

class AtmosPannerAudioProcessor;

class AtmosPannerAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                              private juce::Timer
{
public:
    explicit AtmosPannerAudioProcessorEditor (AtmosPannerAudioProcessor&);
    ~AtmosPannerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    bool presetMatchesProcessor (int presetIndex) const;
    void updatePresetDisplay (bool force = false);
    void cyclePreset (int delta);
    void showStatus (const juce::String& message);
    void savePresetAs();
    void loadPresetFile();

    AtmosPannerAudioProcessor& audioProcessor;

    atmos::ui::AtmosLookAndFeel lookAndFeel;
    atmos::ui::PannerStage stage;
    atmos::ui::MeterStrip meterStrip;
    atmos::ui::PositionCard positionCard;
    atmos::ui::ObjectCard objectCard;
    atmos::ui::AutomationCard automationCard;

    atmos::ui::ObjectView objectView;
    juce::TextButton renderButton { "RENDER" }, objectButton { "OBJECT" };
    void syncMode();
    std::unique_ptr<juce::Drawable> wave, titleArt;
    juce::ComboBox presetBox;
    juce::TextButton previousPresetButton { "<" };
    juce::TextButton nextPresetButton { ">" };
    juce::TextButton saveButton { "SAVE" };
    juce::TextButton loadButton { "LOAD" };

    std::unique_ptr<juce::FileChooser> fileChooser;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    juce::String transientStatus;
    double transientStatusExpiresAt = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AtmosPannerAudioProcessorEditor)
};
