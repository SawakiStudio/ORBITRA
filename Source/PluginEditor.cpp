#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <cmath>

#include <OrbitraBrand.h>

AtmosPannerAudioProcessorEditor::AtmosPannerAudioProcessorEditor (AtmosPannerAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      stage (p),
      meterStrip (p),
      positionCard (p),
      objectCard (p),
      automationCard (p), objectView (p)
{
    setLookAndFeel (&lookAndFeel);
    wave = juce::Drawable::createFromImageData (OrbitraBrand::WaveW_svg, OrbitraBrand::WaveW_svgSize);
    titleArt = juce::Drawable::createFromImageData (OrbitraBrand::ORBITRA_svg, OrbitraBrand::ORBITRA_svgSize);

    addChildComponent (objectView);
    addAndMakeVisible (renderButton);
    addAndMakeVisible (objectButton);
    renderButton.onClick = [this] { audioProcessor.applyPresetValues ({{ "objectMode", 0 }}); syncMode(); };
    objectButton.onClick = [this] { audioProcessor.applyPresetValues ({{ "objectMode", 1 }}); syncMode(); };
    objectButton.setTooltip ("Dry audio and Logic MIDI control. Requires mono-to-mono or stereo-to-stereo. Switch with transport stopped.");
    renderButton.setTooltip ("Render binaural or surround audio inside this insert.");
    addAndMakeVisible (stage);
    addAndMakeVisible (meterStrip);
    addAndMakeVisible (positionCard);
    addAndMakeVisible (objectCard);
    addAndMakeVisible (automationCard);

    // -- Factory preset selector ------------------------------------------------
    const auto& presets = atmos::getFactoryPresets();
    const auto addBank = [&] (const char* name, int first, int last)
    {
        juce::PopupMenu menu;
        for (int i = first; i < last; ++i)
            menu.addItem (i+1, presets[(size_t)i].name);
        presetBox.getRootMenu()->addSubMenu (name, menu);
    };
    const int start = (int)presets.size() - atmos::phraseCount;
    for (int i = 0; i < 4; ++i)
        addBank (atmos::banks[i], start+i*8, start+i*8+8);
    presetBox.addSeparator();
    addBank ("POSITION", 0, 13);
    addBank ("CLASSIC MOTION", 13, 29);
    addBank ("JUMP & FLASH", 29, start);
    presetBox.setTextWhenNothingSelected ("FACTORY PRESETS");
    presetBox.setTooltip ("Factory position and host-synced automation presets.");
    presetBox.setColour (juce::ComboBox::backgroundColourId, atmos::ui::colours::panelRaised);
    presetBox.setWantsKeyboardFocus (false);
    presetBox.onChange = [this]
    {
        const auto index = presetBox.getSelectedId() - 1;
        if (index < 0 || index >= (int) atmos::getFactoryPresets().size())
            return;
        audioProcessor.applyPreset (index);
        showStatus ("PRESET  /  " + juce::String (atmos::getFactoryPresets()[(size_t) index].name));
        updatePresetDisplay (true);
    };
    addAndMakeVisible (presetBox);

    previousPresetButton.setButtonText (juce::String::fromUTF8 ("\u2039"));
    previousPresetButton.setTooltip ("Previous factory preset");
    previousPresetButton.setWantsKeyboardFocus (false);
    previousPresetButton.onClick = [this] { cyclePreset (-1); };
    addAndMakeVisible (previousPresetButton);

    nextPresetButton.setButtonText (juce::String::fromUTF8 ("\u203a"));
    nextPresetButton.setTooltip ("Next factory preset");
    nextPresetButton.setWantsKeyboardFocus (false);
    nextPresetButton.onClick = [this] { cyclePreset (1); };
    addAndMakeVisible (nextPresetButton);

    saveButton.setTooltip ("Save the current state, including the stage position and automation settings, to a .atmos-panner file.");
    saveButton.setWantsKeyboardFocus (false);
    saveButton.onClick = [this] { savePresetAs(); };
    addAndMakeVisible (saveButton);

    loadButton.setTooltip ("Load a .atmos-panner preset file.");
    loadButton.setWantsKeyboardFocus (false);
    loadButton.onClick = [this] { loadPresetFile(); };
    addAndMakeVisible (loadButton);

    tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 650);
    tooltipWindow->setLookAndFeel (&lookAndFeel);

    setResizable (true, true);
    setResizeLimits (1010, 690, 1680, 1000);
    setSize (1120, 740);

    updatePresetDisplay (true);
    stage.refresh();
    meterStrip.refresh();
    positionCard.refresh();
    objectCard.refresh();
    automationCard.refresh();
    syncMode();
    startTimerHz (30);
}

AtmosPannerAudioProcessorEditor::~AtmosPannerAudioProcessorEditor()
{
    stopTimer();
    if (fileChooser != nullptr)
        fileChooser.reset();
    if (tooltipWindow != nullptr)
    {
        tooltipWindow->setLookAndFeel (nullptr);
        tooltipWindow.reset();
    }
    setLookAndFeel (nullptr);
}

bool AtmosPannerAudioProcessorEditor::presetMatchesProcessor (int presetIndex) const
{
    const auto& presets = atmos::getFactoryPresets();
    if (presetIndex < 0 || presetIndex >= (int) presets.size())
        return false;

    if (audioProcessor.objectMode())
    {
        const auto read = [this] (const char* id) { return audioProcessor.apvts.getRawParameterValue (id)->load(); };
        const auto d = atmos::directionFromAngles (read ("azimuth"), read ("elevation"));
        const auto radius = atmos::clamp01 (read ("distance") / 2.f);
        if (std::abs (read ("objectX") - radius*d.x) > .001f
            || std::abs (read ("objectY") - radius*d.y) > .001f
            || std::abs (read ("objectZ") - radius*d.z) > .001f)
            return false;
    }
    for (const auto& value : atmos::getPresetAsFullValues (presets[(size_t) presetIndex]))
    {
        auto* parameter = audioProcessor.apvts.getParameter (value.id);
        if (parameter == nullptr)
            continue;
        const auto expected = parameter->getNormalisableRange().convertTo0to1 (value.actualValue);
        if (std::abs (parameter->getValue() - expected) > 0.0013f)
            return false;
    }
    return true;
}

void AtmosPannerAudioProcessorEditor::updatePresetDisplay (bool force)
{
    if (! force && presetBox.isPopupActive())
        return;

    const auto index = audioProcessor.getCurrentPresetIndex();
    const auto& presets = atmos::getFactoryPresets();
    if (index >= 0 && index < (int) presets.size() && presetMatchesProcessor (index))
    {
        if (presetBox.getSelectedId() != index + 1)
            presetBox.setSelectedId (index + 1, juce::dontSendNotification);
        return;
    }

    if (presetBox.getSelectedId() != 0)
        presetBox.setSelectedId (0, juce::dontSendNotification);
    if (presetBox.getText() != "CUSTOM / EDITED")
        presetBox.setText ("CUSTOM / EDITED", juce::dontSendNotification);
}

void AtmosPannerAudioProcessorEditor::cyclePreset (int delta)
{
    const auto count = (int) atmos::getFactoryPresets().size();
    if (count <= 0)
        return;

    auto index = audioProcessor.getCurrentPresetIndex();
    if (index < 0 || index >= count)
        index = delta >= 0 ? 0 : count - 1;
    else
        index = (index + delta + count) % count;

    audioProcessor.applyPreset (index);
    showStatus ("PRESET  /  " + juce::String (atmos::getFactoryPresets()[(size_t) index].name));
    updatePresetDisplay (true);
}

void AtmosPannerAudioProcessorEditor::showStatus (const juce::String& message)
{
    transientStatus = message;
    transientStatusExpiresAt = juce::Time::getMillisecondCounterHiRes() + 4200.0;
    repaint();
}

void AtmosPannerAudioProcessorEditor::savePresetAs()
{
    auto directory = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                         .getChildFile ("Atmos Panner Presets");
    directory.createDirectory();
    const auto defaultFile = directory.getChildFile ("My ORBITRA Preset.atmos-panner");

    fileChooser = std::make_unique<juce::FileChooser> (
        "Save ORBITRA preset", defaultFile, "*.atmos-panner");

    juce::Component::SafePointer<AtmosPannerAudioProcessorEditor> safeThis (this);
    fileChooser->launchAsync (
        juce::FileBrowserComponent::saveMode
            | juce::FileBrowserComponent::canSelectFiles
            | juce::FileBrowserComponent::warnAboutOverwriting,
        [safeThis] (const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;

            auto file = chooser.getResult();
            if (file == juce::File())
                return;
            if (! file.hasFileExtension ("atmos-panner"))
                file = file.withFileExtension ("atmos-panner");

            juce::MemoryBlock state;
            safeThis->audioProcessor.getStateInformation (state);
            juce::FileOutputStream stream (file);
            auto ok = stream.openedOk();
            if (ok)
            {
                ok = stream.write (state.getData(), state.getSize());
                stream.flush();
                if (stream.getStatus().failed())
                    ok = false;
            }
            safeThis->showStatus (ok ? "SAVED  /  " + file.getFileName()
                                     : "SAVE FAILED  /  CHECK THE DESTINATION");
        });
}

void AtmosPannerAudioProcessorEditor::loadPresetFile()
{
    auto directory = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                         .getChildFile ("Atmos Panner Presets");
    directory.createDirectory();

    fileChooser = std::make_unique<juce::FileChooser> (
        "Load ORBITRA preset", directory, "*.atmos-panner");

    juce::Component::SafePointer<AtmosPannerAudioProcessorEditor> safeThis (this);
    fileChooser->launchAsync (
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safeThis] (const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;

            const auto file = chooser.getResult();
            if (file == juce::File())
                return;

            juce::MemoryBlock state;
            if (! file.loadFileAsData (state) || state.getSize() == 0)
            {
                safeThis->showStatus ("LOAD FAILED  /  THE FILE COULD NOT BE READ");
                return;
            }

            safeThis->audioProcessor.setStateInformation (state.getData(), (int) state.getSize());
            safeThis->updatePresetDisplay (true);
            safeThis->showStatus ("LOADED  /  " + file.getFileName());
        });
}

void AtmosPannerAudioProcessorEditor::syncMode()
{
    const bool dry = audioProcessor.objectMode();
    const bool changed = dry != objectView.isVisible();
    objectView.setVisible (dry);
    if (changed) resized();
    stage.setVisible (!dry);
    meterStrip.setVisible (!dry);
    objectCard.setVisible (!dry);
    positionCard.setVisible (!dry);
    renderButton.setEnabled (audioProcessor.getTotalNumOutputChannels() > 1);
    objectButton.setEnabled (audioProcessor.getTotalNumOutputChannels() <= 2
                             && audioProcessor.getTotalNumInputChannels() == audioProcessor.getTotalNumOutputChannels());
    objectButton.setToggleState (dry, juce::dontSendNotification);
    renderButton.setToggleState (!dry, juce::dontSendNotification);
}

void AtmosPannerAudioProcessorEditor::timerCallback()
{
    syncMode();
    if (objectView.isVisible()) objectView.refresh();
    else
    {
        stage.refresh();
        meterStrip.refresh();
        positionCard.refresh();
        objectCard.refresh();
    }
    automationCard.refresh();
    updatePresetDisplay (false);

    if (transientStatus.isNotEmpty()
        && juce::Time::getMillisecondCounterHiRes() > transientStatusExpiresAt)
    {
        transientStatus.clear();
        repaint();
    }
}

void AtmosPannerAudioProcessorEditor::resized()
{
    const auto w = getWidth();
    const auto h = getHeight();
    const int outer = 18;
    const int headerHeight = 76;
    const int footerReserve = 30;
    const int gap = 12;
    const int meterHeight = 84;

    const int contentTop = headerHeight;
    const int contentBottom = h - footerReserve;
    const int contentHeight = contentBottom - contentTop;

    const int rightWidth = juce::jlimit (372, 410, juce::roundToInt ((float) w * 0.345f));
    const int leftX = outer;
    const int leftWidth = w - outer * 2 - gap - rightWidth;
    const int rightX = w - outer - rightWidth;

    objectView.setBounds (leftX, contentTop, w - outer * 2, contentHeight);
    objectView.layout (rightWidth);
    renderButton.setBounds (298, 18, 84, 33);
    objectButton.setBounds (386, 18, 84, 33);
    const int stageHeight = contentHeight - meterHeight - gap;
    stage.setBounds (leftX, contentTop, leftWidth, stageHeight);
    meterStrip.setBounds (leftX, contentTop + stageHeight + gap, leftWidth, meterHeight);

    const int positionHeight = 142;
    const int objectHeight = 184;
    positionCard.setBounds (rightX, contentTop, rightWidth, positionHeight);
    objectCard.setBounds (rightX, contentTop + positionHeight + gap, rightWidth, objectHeight);
    automationCard.setBounds (rightX, contentTop + positionHeight + objectHeight + gap * 2,
                              rightWidth, contentHeight - positionHeight - objectHeight - gap * 2);

    if (objectView.isVisible()) automationCard.setBounds (objectView.automationArea().translated (leftX,contentTop));

    // Header controls, laid out from the right edge inwards.
    const int controlY = 18;
    const int controlHeight = 33;
    int x = w - outer;

    loadButton.setBounds (x - 54, controlY, 54, controlHeight);
    x -= 54 + 6;
    saveButton.setBounds (x - 54, controlY, 54, controlHeight);
    x -= 54 + 12;
    nextPresetButton.setBounds (x - 30, controlY, 30, controlHeight);
    x -= 30;
    const int presetWidth = 304;
    presetBox.setBounds (x - presetWidth, controlY, presetWidth, controlHeight);
    x -= presetWidth;
    previousPresetButton.setBounds (x - 30, controlY, 30, controlHeight);
}

void AtmosPannerAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto w = bounds.getWidth();
    const auto h = bounds.getHeight();

    juce::ColourGradient background (atmos::ui::colours::backgroundTop, 0.0f, 0.0f,
                                     atmos::ui::colours::backgroundBottom, 0.0f, h, false);
    g.setGradientFill (background);
    g.fillRect (bounds);

    // Very soft coloured ambient glows behind the instrument.
    juce::ColourGradient topGlow (atmos::ui::colours::teal.withAlpha (0.085f), w * 0.20f, 0.0f,
                                  atmos::ui::colours::teal.withAlpha (0.0f), w * 0.20f + 560.0f, 0.0f,
                                  true);
    g.setGradientFill (topGlow);
    g.fillRect (0.0f, 0.0f, w, 470.0f);

    juce::ColourGradient sideGlow (atmos::ui::colours::amber.withAlpha (0.035f), w * 0.94f, h * 0.77f,
                                   atmos::ui::colours::amber.withAlpha (0.0f), w * 0.94f + 380.0f,
                                   h * 0.77f, true);
    g.setGradientFill (sideGlow);
    g.fillRect (w * 0.52f, h * 0.35f, w * 0.48f, h * 0.65f);

    // Header rule.
    g.setColour (atmos::ui::colours::borderSoft.withAlpha (0.72f));
    g.drawLine (18.0f, 68.0f, w - 18.0f, 68.0f, 1.0f);

    if (wave) wave->drawWithin (g, { 16, 14, 68, 40 }, juce::RectanglePlacement::centred, 1.f);
    if (titleArt) titleArt->drawWithin (g, { 98, 10, 171, 28 }, juce::RectanglePlacement::centred, 1.f);
    g.setColour (atmos::ui::colours::teal);
    g.setFont (atmos::ui::makeFont (13.f, true, false, .23f));
    g.drawText ("SAWAKI STUDIO", 99, 39, 167, 18, juce::Justification::centred, false);

    // Footer rule and text.
    g.setColour (atmos::ui::colours::borderSoft.withAlpha (0.55f));
    g.drawLine (18.0f, h - 28.0f, w - 18.0f, h - 28.0f, 1.0f);

    const auto statusActive = transientStatus.isNotEmpty()
                           && juce::Time::getMillisecondCounterHiRes() <= transientStatusExpiresAt;
    g.setColour (statusActive ? atmos::ui::colours::teal : atmos::ui::colours::dim);
    g.setFont (atmos::ui::makeFont (12.f, false, false, 0.015f));
    g.drawText (statusActive ? transientStatus
                             : "SPATIAL OBJECT PANNER    /    Independent software, not affiliated with or certified by Dolby Laboratories.",
                juce::Rectangle<float> (18.0f, h - 23.0f, w - 218.0f, 15.0f),
                juce::Justification::centredLeft, false);

    g.setColour (atmos::ui::colours::dim);
    g.setFont (atmos::ui::makeFont (9.4f, true, false, 0.08f));
    g.drawText ("ORBITRA    /    v1.7.0",
                juce::Rectangle<float> (w - 212.0f, h - 23.0f, 194.0f, 15.0f),
                juce::Justification::centredRight, false);
}
