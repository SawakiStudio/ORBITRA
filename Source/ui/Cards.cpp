#include "Cards.h"

#include <cmath>

namespace atmos::ui
{
namespace
{
float readRaw (const AtmosPannerAudioProcessor& processor, const char* id)
{
    if (const auto* value = processor.apvts.getRawParameterValue (id))
        return value->load (std::memory_order_relaxed);
    return 0.0f;
}

juce::String signedDegrees (float degrees)
{
    return (degrees > 0.0f ? "+" : "") + juce::String (juce::roundToInt (degrees))
         + juce::String::fromUTF8 ("\u00b0");
}

juce::String signedDecibels (float db)
{
    return (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
}

juce::String meterText (float linear)
{
    if (linear <= 0.00001f)
        return juce::String::fromUTF8 ("-\u221e");
    return (linear > 1.0f ? "+" : "") + juce::String (20.0f * std::log10 (linear), 1);
}

float meterFraction (float linear)
{
    const auto db = linear > 0.000001f ? 20.0f * std::log10 (linear) : -100.0f;
    return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
}

} // namespace

// ============================================================================
// PositionCard
// ============================================================================
PositionCard::PositionCard (AtmosPannerAudioProcessor& p)
    : audioProcessor (p)
{
    setInterceptsMouseClicks (false, false);
}

void PositionCard::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawCard (g, bounds);

    drawCaption (g, "POSITION", { 16.0f, 12.0f, 150.0f, 20.0f }, colours::text, 12.0f);

    const auto motion = audioProcessor.activeMotion();
    const auto automatic = motion > 0;
    const auto pill = juce::Rectangle<float> (bounds.getWidth() - 82.0f, 13.0f, 66.0f, 20.0f);
    drawPill (g, pill, automatic ? "AUTO" : "MANUAL",
              automatic ? colours::teal.withAlpha (0.15f) : colours::panelRaised,
              automatic ? colours::teal : colours::muted, 8.4f);

    const auto contentLeft = 16.0f;
    const auto contentWidth = bounds.getWidth() - 32.0f;
    const auto cellWidth = contentWidth / 3.0f;
    const auto labelY = 43.0f;
    const auto valueY = 57.0f;

    struct Cell { const char* label; juce::String value; };
    const Cell cells[] = {
        { "AZIMUTH",
          signedDegrees (audioProcessor.live.azimuth.load (std::memory_order_relaxed)) },
        { "ELEVATION",
          signedDegrees (audioProcessor.live.elevation.load (std::memory_order_relaxed)) },
        { "DISTANCE",
          juce::String (audioProcessor.live.distance.load (std::memory_order_relaxed), 2) + " m" }
    };

    for (int i = 0; i < 3; ++i)
    {
        const auto x = contentLeft + cellWidth * (float) i;
        if (i > 0)
        {
            g.setColour (colours::borderSoft);
            g.drawLine (x, labelY + 2.0f, x, valueY + 34.0f, 1.0f);
        }

        drawCaption (g, cells[i].label,
                     { x + (i == 0 ? 0.0f : 11.0f), labelY, cellWidth - 10.0f, 14.0f },
                     i == 0 ? colours::amber.withAlpha (0.88f)
                            : (i == 1 ? colours::teal.withAlpha (0.88f) : colours::muted),
                     8.0f);

        g.setColour (colours::text);
        g.setFont (makeFont (23.0f, true, true));
        g.drawText (cells[i].value,
                    juce::Rectangle<float> (x + (i == 0 ? 0.0f : 11.0f), valueY,
                                            cellWidth - 8.0f, 34.0f),
                    juce::Justification::centredLeft, false);
    }

    g.setColour (colours::borderSoft.withAlpha (0.75f));
    g.drawLine (contentLeft, valueY + 44.0f, bounds.getWidth() - 16.0f,
                valueY + 44.0f, 1.0f);

    juce::String footer;
    if (automatic)
        footer = "CENTRE   AZ " + signedDegrees (readRaw (audioProcessor, paramIds::azimuth))
               + "   EL " + signedDegrees (readRaw (audioProcessor, paramIds::elevation))
               + "   DIST " + juce::String (readRaw (audioProcessor, paramIds::distance), 2) + " m";
    else
        footer = "MANUAL   /   DRAG THE STAGE TO POSITION";

    g.setColour (automatic ? colours::amber.withAlpha (0.79f) : colours::dim);
    g.setFont (makeFont (9.4f, false, true, automatic ? 0.0f : 0.04f));
    g.drawText (footer, juce::Rectangle<float> (16.0f, (float) getHeight() - 28.0f,
                                                bounds.getWidth() - 32.0f, 16.0f),
                juce::Justification::centredLeft, false);
}

// ============================================================================
// LabeledKnob
// ============================================================================
LabeledKnob::LabeledKnob (AtmosPannerAudioProcessor& p, const char* parameterId,
                          const juce::String& name, std::function<juce::String (float)> formatter)
    : audioProcessor (p), formatValue (std::move (formatter))
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f, true);
    slider.setScrollWheelEnabled (true);
    slider.setTooltip ("Drag vertically or use the mouse wheel. Host automation is fully supported.");
    addAndMakeVisible (slider);

    nameLabel.setText (name, juce::dontSendNotification);
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setColour (juce::Label::textColourId, colours::muted);
    nameLabel.setFont (makeFont (8.5f, true, false, 0.11f));
    nameLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (nameLabel);

    valueLabel.setJustificationType (juce::Justification::centred);
    valueLabel.setColour (juce::Label::textColourId, colours::text);
    valueLabel.setFont (makeFont (13.0f, true, true));
    valueLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (valueLabel);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.apvts, parameterId, slider);

    updateValueLabel();
    lastActiveState = true;
    updateActiveState();
}

void LabeledKnob::resized()
{
    const auto w = getWidth();
    const auto h = getHeight();
    const auto sliderSide = juce::jlimit (48, 84, juce::jmin (w - 6, h - 46));
    const auto sliderY = juce::jmax (0, (h - sliderSide - 44) / 2);

    slider.setBounds ((w - sliderSide) / 2, sliderY, sliderSide, sliderSide);
    valueLabel.setBounds (0, sliderY + sliderSide - 6, w, 22);
    nameLabel.setBounds (0, sliderY + sliderSide + 15, w, 16);
}

void LabeledKnob::updateValueLabel()
{
    valueLabel.setText (formatValue ((float) slider.getValue()), juce::dontSendNotification);
}

void LabeledKnob::updateActiveState()
{
    const auto active = ! binauralOnly
                      || layoutIsBinaural (audioProcessor.live.activeLayout.load());
    if (active == lastActiveState)
        return;
    lastActiveState = active;
    slider.setEnabled (active);
    setAlpha (active ? 1.0f : 0.34f);
    nameLabel.setColour (juce::Label::textColourId,
                         active ? colours::muted : colours::dim);
    slider.setTooltip (active
                           ? "Drag vertically or use the mouse wheel. Host automation is fully supported."
                           : "ROOM is used by the binaural renderer. Switch the output bus to stereo to hear it.");
}

void LabeledKnob::refresh()
{
    updateValueLabel();
    updateActiveState();
}

// ============================================================================
// ObjectCard
// ============================================================================
ObjectCard::ObjectCard (AtmosPannerAudioProcessor& p)
{
    distanceKnob = std::make_unique<LabeledKnob> (
        p, paramIds::distance, "DISTANCE",
        [] (float v) { return juce::String (v, 2) + " m"; });
    sizeKnob = std::make_unique<LabeledKnob> (
        p, paramIds::size, "SIZE",
        [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; });
    gainKnob = std::make_unique<LabeledKnob> (
        p, paramIds::gain, "GAIN",
        [] (float v) { return signedDecibels (v); });
    roomKnob = std::make_unique<LabeledKnob> (
        p, paramIds::room, "ROOM",
        [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; });
    roomKnob->setBinauralOnly (true);

    for (auto* knob : { distanceKnob.get(), sizeKnob.get(), gainKnob.get(), roomKnob.get() })
        addAndMakeVisible (knob);
}

void ObjectCard::resized()
{
    const auto top = 38;
    const auto bottom = getHeight() - 6;
    const auto width = getWidth() - 20;
    const auto cellWidth = width / 4;
    LabeledKnob* const knobs[] = { distanceKnob.get(), sizeKnob.get(), gainKnob.get(), roomKnob.get() };

    for (int i = 0; i < 4; ++i)
        knobs[i]->setBounds (10 + cellWidth * i, top, cellWidth, bottom - top);
}

void ObjectCard::paint (juce::Graphics& g)
{
    drawCard (g, getLocalBounds().toFloat());
    drawCaption (g, "OBJECT", { 16.0f, 12.0f, 120.0f, 20.0f }, colours::text, 12.0f);
    drawCaption (g, "SIZE  /  LEVEL  /  SPACE", { (float) getWidth() - 186.0f, 15.0f,
                                                   170.0f, 14.0f },
                 colours::dim, 8.1f);
}

void ObjectCard::refresh()
{
    distanceKnob->refresh();
    sizeKnob->refresh();
    gainKnob->refresh();
    roomKnob->refresh();
    repaint();
}

// ============================================================================
// AutomationCard
// ============================================================================
AutomationCard::AutomationCard (AtmosPannerAudioProcessor& p)
    : audioProcessor (p)
{
    for (int i = 0; i < kMotionCount; ++i)
        motionCombo.addItem (getMotionName (i), i + 1);
    for (int bank = 0; bank < 4; ++bank)
    {
        juce::PopupMenu menu;
        for (int j = bank*8; j < bank*8+8; ++j)
            menu.addItem (kMotionCount+j+1, phrases[j].name);
        motionCombo.getRootMenu()->addSubMenu (banks[bank], menu);
    }
    motionCombo.setTooltip ("Choose a host-tempo-synced movement pattern. OFF leaves the object manual.");
    motionCombo.setColour (juce::ComboBox::backgroundColourId, colours::panelRaised);
    addAndMakeVisible (motionCombo);

    for (int i = 0; i < kCycleChoiceCount; ++i)
        cycleCombo.addItem (getCycleName (i), i + 1);
    cycleCombo.setTooltip ("Length of one full automation cycle in bars (4/4).");
    cycleCombo.setColour (juce::ComboBox::backgroundColourId, colours::panelRaised);
    addAndMakeVisible (cycleCombo);

    cycleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        audioProcessor.apvts, paramIds::cycle, cycleCombo);

    motionCombo.onChange = [this]
    {
        const int m = motionCombo.getSelectedId()-1;
        if (m < 0) return;
        if (m >= kMotionCount)
            audioProcessor.applyPresetValues ({{ "phrase", (float)(m-kMotionCount+1) }});
        else
            audioProcessor.applyPresetValues ({{ paramIds::motion, (float)m }, { "phrase", 0 }});
        repaint();
    };

    depthSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    depthSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    depthSlider.setTooltip ("Scales the movement. Some orbit patterns keep their full circular path and use DEPTH for height and distance motion.");
    addAndMakeVisible (depthSlider);
    depthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.apvts, paramIds::depth, depthSlider);

    motionCombo.setSelectedId (audioProcessor.activeMotion()+1, juce::dontSendNotification);
}

void AutomationCard::resized()
{
    const auto w = getWidth();
    const auto h = getHeight();
    const auto cycleWidth = 88;
    const auto comboTop = 50;
    const auto comboHeight = 34;
    cycleCombo.setBounds (w - 14 - cycleWidth, comboTop, cycleWidth, comboHeight);
    motionCombo.setBounds (14, comboTop, w - 14 - cycleWidth - 8 - 14, comboHeight);
    depthSlider.setBounds (61, 134, w - 61 - 54, 25);

    // Keep the lower annotations anchored to the bottom of the card, so the
    // description and depth row get the breathing room when the window grows.
    (void) h;
}

juce::String AutomationCard::buildCentreCaption() const
{
    const auto motion = audioProcessor.activeMotion();
    if (audioProcessor.objectMode())
        return motion > 0 ? "HEIGHT   /   ONE CYCLE" : "MANUAL   /   DRAG XY OR ENTER VALUES";
    if (motion <= 0)
        return "MANUAL POSITION   /   AUTOMATION DISENGAGED";

    return "CENTRE   AZ " + signedDegrees (readRaw (audioProcessor, paramIds::azimuth))
         + "   EL " + signedDegrees (readRaw (audioProcessor, paramIds::elevation))
         + "   DIST " + juce::String (readRaw (audioProcessor, paramIds::distance), 2) + " m";
}

void AutomationCard::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto w = bounds.getWidth();
    const auto h = bounds.getHeight();
    drawCard (g, bounds);

    drawCaption (g, "AUTOMATION", { 16.0f, 12.0f, 150.0f, 20.0f }, colours::text, 12.0f);

    // Clock status.
    const auto fromHost = audioProcessor.live.clockFromHost.load();
    const auto playing = audioProcessor.live.transportPlaying.load();
    const auto status = ! fromHost ? "FREE RUN" : (playing ? "HOST SYNC" : "TRANSPORT STOPPED");
    const auto statusColour = (fromHost && playing) ? colours::teal : colours::muted;
    g.setColour (statusColour);
    g.setFont (makeFont (8.3f, true, false, 0.09f));
    g.drawText (status, juce::Rectangle<float> (w - 152.0f, 14.0f, 138.0f, 16.0f),
                juce::Justification::centredRight, false);

    drawCaption (g, "MOTION", { 16.0f, 37.0f, 100.0f, 12.0f }, colours::muted, 8.0f);
    drawCaption (g, "CYCLE", { w - 102.0f, 37.0f, 86.0f, 12.0f }, colours::muted, 8.0f);

    const auto motion = audioProcessor.activeMotion();
    g.setColour (colours::muted);
    g.setFont (makeFont (11.0f, false));
    g.drawFittedText (getMotionDescription (motion),
                      juce::Rectangle<int> (16, 91, (int) w - 32, 36),
                      juce::Justification::topLeft, 2, 0.92f);

    // Depth row labels (the slider itself is a child).
    drawCaption (g, "DEPTH", { 16.0f, 143.0f, 56.0f, 14.0f }, colours::muted, 8.0f);
    g.setColour (colours::text);
    g.setFont (makeFont (15.0f, true, true));
    g.drawText (juce::String (juce::roundToInt (depthSlider.getValue())) + "%",
                juce::Rectangle<float> (w - 52.0f, 140.0f, 40.0f, 16.0f),
                juce::Justification::centredRight, false);

    // Centre/base caption.
    g.setColour (motion > 0 ? colours::amber.withAlpha (0.72f) : colours::dim);
    g.setFont (makeFont (12.0f, false, true));
    const bool plot = audioProcessor.objectMode() && motion > 0;
    g.drawText (buildCentreCaption(),
                juce::Rectangle<float> (16.0f, plot ? 177.f : h - 57.0f, w - 32.0f, 14.0f),
                juce::Justification::centredLeft, false);

    if (plot)
    {
        const Vec3 anchor { readRaw (audioProcessor, "objectX"), readRaw (audioProcessor, "objectY"),
                            readRaw (audioProcessor, "objectZ") };
        const float amount = readRaw (audioProcessor, "depth") * .01f;
        const float chartHeight = h-235.f;
        g.setColour (colours::fieldDeep);
        g.fillRoundedRectangle (16,199,w-32,h-225,6);
        for (int j=1; j<8; ++j)
        {
            g.setColour (colours::muted.withAlpha (j==4 ? .36f : .15f));
            const float x = 16.f+(w-32.f)*(float)j/8.f;
            g.drawLine (x,199,x,h-26,1);
        }
        juce::Path curve;
        for (int i = 0; i <= 160; ++i)
        {
            const float t = (float)i / 160.f;
            const float y = h - 31.f - objectMotion (anchor, motion, t, amount).z * chartHeight;
            if (i == 0) curve.startNewSubPath (16.f, y);
            else curve.lineTo (16.f + t * (w - 32.f), y);
        }
        g.setColour (colours::amber);
        g.strokePath (curve, juce::PathStrokeType (2.f));
        curve.lineTo (w-16,h-26);
        curve.lineTo (16,h-26);
        curve.closeSubPath();
        g.setColour (colours::amber.withAlpha (.12f));
        g.fillPath (curve);
        const float t = audioProcessor.live.phase.load();
        const float x = 16.f+t*(w-32.f);
        g.setColour (colours::text);
        g.drawLine (x,199,x,h-26,1.2f);
        g.setColour (colours::amber);
        g.fillEllipse (x-5,h-36.f-objectMotion (anchor,motion,t,amount).z*chartHeight,10,10);
    }

    // Phase strip: background, quarter ticks, progress fill, moving marker.
    const auto phase = audioProcessor.live.phase.load (std::memory_order_relaxed);
    const auto bar = juce::Rectangle<float> (16.0f, h - 17.0f, w - 32.0f, 5.0f);
    g.setColour (colours::borderSoft);
    g.fillRoundedRectangle (bar, 2.5f);

    for (const float tick : { 0.25f, 0.5f, 0.75f })
    {
        g.setColour (colours::dim.withAlpha (0.45f));
        g.drawLine (bar.getX() + bar.getWidth() * tick, bar.getY() - 2.0f,
                    bar.getX() + bar.getWidth() * tick, bar.getBottom() + 2.0f, 1.0f);
    }

    if (motion > 0)
    {
        const auto p = juce::jlimit (0.0f, 1.0f, phase);
        const auto markerX = bar.getX() + bar.getWidth() * p;
        g.setColour (colours::teal.withAlpha (0.76f));
        g.fillRoundedRectangle (bar.withRight (juce::jmax (bar.getX() + 2.5f, markerX)), 2.5f);
        g.setColour (colours::teal.withAlpha (0.22f));
        g.fillEllipse (markerX - 8.0f, bar.getCentreY() - 8.0f, 16.0f, 16.0f);
        g.setColour (colours::text);
        g.fillEllipse (markerX - 3.0f, bar.getCentreY() - 3.0f, 6.0f, 6.0f);
    }
}

void AutomationCard::refresh()
{
    const auto id = audioProcessor.activeMotion()+1;
    if (motionCombo.getSelectedId() != id && !motionCombo.isPopupActive())
        motionCombo.setSelectedId (id, juce::dontSendNotification);
    repaint();
}

// ============================================================================
// MeterStrip
// ============================================================================
ChannelBypassButton::ChannelBypassButton()
{
    setClickingTogglesState (true);
    setWantsKeyboardFocus (false);
}

void ChannelBypassButton::paintButton (juce::Graphics& g,
                                       bool shouldDrawButtonAsHighlighted,
                                       bool shouldDrawButtonAsDown)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const auto bypassed = getToggleState();
    const auto enabled = isEnabled();

    auto fill = bypassed ? colours::danger.withAlpha (enabled ? 0.20f : 0.10f)
                         : colours::panelRaised;
    if (shouldDrawButtonAsDown)
        fill = fill.darker (0.12f);
    else if (shouldDrawButtonAsHighlighted)
        fill = fill.brighter (0.12f);
    if (! enabled)
        fill = fill.withMultipliedAlpha (0.55f);

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, 5.0f);
    g.setColour (bypassed ? colours::danger.withAlpha (enabled ? 0.72f : 0.32f)
                          : colours::borderSoft);
    g.drawRoundedRectangle (bounds, 5.0f, 1.0f);

    g.setColour (bypassed ? colours::danger.withAlpha (enabled ? 0.95f : 0.35f)
                          : (enabled ? colours::muted : colours::dim));
    g.setFont (makeFont (8.1f, true, false, 0.02f));
    g.drawText (getButtonText(), getLocalBounds().toFloat(),
                juce::Justification::centred, false);

    if (bypassed)
    {
        g.setColour (colours::danger.withAlpha (enabled ? 0.85f : 0.30f));
        g.drawLine (bounds.getX() + 5.0f, bounds.getBottom() - 5.0f,
                    bounds.getRight() - 5.0f, bounds.getY() + 5.0f, 1.1f);
    }
}

MeterStrip::MeterStrip (AtmosPannerAudioProcessor& p)
    : audioProcessor (p)
{
    setInterceptsMouseClicks (false, true);

    for (int channel = 0; channel < kSpeakerCount; ++channel)
    {
        bypassButtons[(size_t) channel] = std::make_unique<ChannelBypassButton>();
        auto& button = *bypassButtons[(size_t) channel];
        addAndMakeVisible (button);
        bypassAttachments[(size_t) channel] =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
                audioProcessor.apvts, paramIds::channelBypassIds[channel], button);
    }

    updateBypassButtons (audioProcessor.live.activeLayout.load (std::memory_order_relaxed));
}

void MeterStrip::updateBypassButtons (int layoutIndex)
{
    displayedLayout = juce::jlimit (0, kLayoutCount - 1, layoutIndex);
    const auto& layout = getLayoutInfo (displayedLayout);
    const auto& table = getSpeakerTable();

    for (int channel = 0; channel < kSpeakerCount; ++channel)
    {
        auto& button = *bypassButtons[(size_t) channel];
        const bool active = channel < layout.numChannels;
        button.setVisible (active);
        if (! active)
            continue;

        const auto speakerType = layout.speakerTypes[(size_t) channel];
        const auto shortName = speakerType >= 0
            ? juce::String (table[(size_t) speakerType].shortName)
            : juce::String ("Ch");
        button.setButtonText (shortName);

        const bool isLfe = channel == kLfeChannel && layout.numChannels > 3;
        button.setEnabled (! isLfe);
        button.setTooltip (isLfe
            ? "LFE is always silent for object panning."
            : "Bypass " + shortName
                + ": mute this output channel and move its energy to the remaining speakers.");
    }

    resized();
    repaint();
}

void MeterStrip::resized()
{
    const auto layoutIndex = audioProcessor.live.activeLayout.load (std::memory_order_relaxed);
    const auto& layout = getLayoutInfo (layoutIndex);
    const auto w = (float) getWidth();
    const auto buttonY = (float) getHeight() - 23.0f;

    if (layoutIsBinaural (layoutIndex))
    {
        bypassButtons[0]->setBounds (16, (int) buttonY, 38, 18);
        bypassButtons[1]->setBounds (60, (int) buttonY, 38, 18);
        return;
    }

    const auto totalLeft = 12.0f;
    const auto totalWidth = w - 24.0f;
    const auto columnWidth = totalWidth / (float) layout.numChannels;
    for (int channel = 0; channel < layout.numChannels; ++channel)
    {
        const auto buttonWidth = juce::jlimit (28, 52, juce::roundToInt (columnWidth - 4.0f));
        const auto columnX = totalLeft + columnWidth * (float) channel;
        const auto x = juce::roundToInt (columnX + (columnWidth - (float) buttonWidth) * 0.5f);
        bypassButtons[(size_t) channel]->setBounds (x, (int) buttonY, buttonWidth, 18);
    }
}

void MeterStrip::refresh()
{
    const auto activeLayout = audioProcessor.live.activeLayout.load (std::memory_order_relaxed);
    if (activeLayout != displayedLayout)
        updateBypassButtons (activeLayout);
    repaint();
}

void MeterStrip::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto w = bounds.getWidth();
    const auto h = bounds.getHeight();
    drawCard (g, bounds, 12.0f);

    const auto activeLayout = audioProcessor.live.activeLayout.load (std::memory_order_relaxed);
    const auto binaural = layoutIsBinaural (activeLayout);
    drawCaption (g, "OUTPUT LEVELS", { 16.0f, 9.0f, 150.0f, 14.0f }, colours::muted, 8.4f);
    g.setColour (colours::dim);
    g.setFont (makeFont (7.3f, true, false, 0.04f));
    g.drawText ("CLICK CHANNEL TO BYPASS",
                juce::Rectangle<float> (159.0f, 10.0f, 200.0f, 13.0f),
                juce::Justification::centredLeft, false);

    if (binaural)
    {
        g.setColour (colours::dim);
        g.setFont (makeFont (8.2f, true, false, 0.07f));
        g.drawText ("BINAURAL  /  L + R",
                    juce::Rectangle<float> (w - 170.0f, 10.0f, 154.0f, 13.0f),
                    juce::Justification::centredRight, false);

        const auto left = audioProcessor.live.meter[0].load (std::memory_order_relaxed);
        const auto right = audioProcessor.live.meter[1].load (std::memory_order_relaxed);
        const float values[] = { left, right };
        const char* labels[] = { "L", "R" };
        const auto barX = 42.0f;
        const auto barW = w - barX - 64.0f;

        for (int row = 0; row < 2; ++row)
        {
            const auto y = 29.0f + (float) row * 17.0f;
            g.setColour (colours::dim);
            g.setFont (makeFont (8.6f, true, false, 0.05f));
            g.drawText (labels[row], juce::Rectangle<float> (16.0f, y - 5.0f, 18.0f, 13.0f),
                        juce::Justification::centredLeft, false);

            const auto bar = juce::Rectangle<float> (barX, y, barW, 7.0f);
            g.setColour (colours::borderSoft);
            g.fillRoundedRectangle (bar, 3.5f);
            const auto fraction = meterFraction (values[row]);
            if (fraction > 0.0f)
            {
                const auto fill = bar.withWidth (juce::jmax (3.0f, bar.getWidth() * fraction));
                const auto db = values[row] > 1.0e-6f ? 20.0f * std::log10 (values[row]) : -100.0f;
                g.setColour (db > -3.0f ? colours::amber : colours::teal);
                g.fillRoundedRectangle (fill, 3.5f);
            }

            g.setColour (colours::muted);
            g.setFont (makeFont (9.6f, true, true));
            g.drawText (meterText (values[row]),
                        juce::Rectangle<float> (w - 58.0f, y - 5.0f, 42.0f, 15.0f),
                        juce::Justification::centredRight, false);
        }
        return;
    }

    const auto& layout = getLayoutInfo (activeLayout);
    g.setColour (colours::dim);
    g.setFont (makeFont (8.2f, true, false, 0.07f));
    g.drawText (juce::String (layout.name) + "  /  LFE UNUSED",
                juce::Rectangle<float> (w - 190.0f, 10.0f, 174.0f, 13.0f),
                juce::Justification::centredRight, false);

    const auto gap = 5.0f;
    const auto totalLeft = 12.0f;
    const auto totalWidth = w - 24.0f;
    const auto numChannels = layout.numChannels;
    const auto columnWidth = totalWidth / (float) numChannels;
    const auto top = 25.0f;
    const auto bottom = h - 28.0f;

    for (int c = 0; c < numChannels; ++c)
    {
        const auto columnX = totalLeft + columnWidth * (float) c;
        const auto barW = juce::jmin (16.0f, columnWidth - gap);
        const auto barX = columnX + (columnWidth - barW) * 0.5f;
        const auto bar = juce::Rectangle<float> (barX, top, barW, juce::jmax (8.0f, bottom - top));

        g.setColour (colours::borderSoft.withAlpha (c == kLfeChannel ? 0.55f : 0.9f));
        g.fillRoundedRectangle (bar, 3.0f);

        if (c != kLfeChannel)
        {
            const auto linear = audioProcessor.live.meter[(size_t) c].load (std::memory_order_relaxed);
            const auto fraction = meterFraction (linear);
            if (fraction > 0.0f)
            {
                const auto fillH = juce::jmax (3.0f, bar.getHeight() * fraction);
                const auto fill = bar.withTop (bar.getBottom() - fillH);
                const auto db = linear > 1.0e-6f ? 20.0f * std::log10 (linear) : -100.0f;
                juce::ColourGradient gradient (colours::teal, bar.getX(), bar.getBottom(),
                                               db > -3.0f ? colours::amber : colours::teal.brighter (0.2f),
                                               bar.getX(), bar.getY(), false);
                g.setGradientFill (gradient);
                g.fillRoundedRectangle (fill, 3.0f);
            }
        }

    }
}
} // namespace atmos::ui
