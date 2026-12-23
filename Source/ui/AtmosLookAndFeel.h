#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace atmos::ui
{
namespace colours
{
inline const juce::Colour backgroundTop    { 0xff12100d };
inline const juce::Colour backgroundBottom { 0xff090909 };
inline const juce::Colour panelTop         { 0xff201f1d };
inline const juce::Colour panelBottom      { 0xff121211 };
inline const juce::Colour panelRaised      { 0xff2e2c29 };
inline const juce::Colour border           { 0xff474139 };
inline const juce::Colour borderSoft       { 0xff39342c };
inline const juce::Colour text             { 0xfff4ede2 };
inline const juce::Colour muted            { 0xffd5cdbf };
inline const juce::Colour dim              { 0xffada695 };
inline const juce::Colour teal             { 0xffd7af6f };
inline const juce::Colour tealDim          { 0xffd7af6f };
inline const juce::Colour amber            { 0xffffac48 };
inline const juce::Colour amberSoft        { 0xffe7b86b };
inline const juce::Colour fieldDeep        { 0xff0c0c0b };
inline const juce::Colour fieldGlow        { 0xff29241c };
inline const juce::Colour danger           { 0xffff6b62 };
inline const juce::Colour roomWall         { 0xff302b24 };
inline const juce::Colour roomWire         { 0xffa38f70 };
inline const juce::Colour roomGrid         { 0xff524838 };
inline const juce::Colour speakerBlue      { 0xffb58b47 };
inline const juce::Colour speakerBlueLight { 0xfff0cb86 };
} // namespace colours

juce::Font makeFont (float height, bool bold = false, bool monospaced = false,
                     float tracking = 0.0f);

/** Draws the standard rounded, top-lit card used throughout the editor. */
void drawCard (juce::Graphics&, juce::Rectangle<float> bounds, float corner = 13.0f);

/** Draws a small uppercase caption with the editor's typical tracking. */
void drawCaption (juce::Graphics&, const juce::String&, juce::Rectangle<float>,
                  juce::Colour, float height = 9.5f);

/** A small rounded status pill. */
void drawPill (juce::Graphics&, juce::Rectangle<float>, const juce::String&,
               juce::Colour fill, juce::Colour textColour, float fontHeight = 9.0f);

class AtmosLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    AtmosLookAndFeel();

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;

    juce::Font getLabelFont (juce::Label& label) override
    {
        if (dynamic_cast<juce::Slider*> (label.getParentComponent()) != nullptr)
            return makeFont (24, true, true);
        return label.getFont();
    }
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&,
                         bool shouldDrawButtonAsHighlighted,
                         bool shouldDrawButtonAsDown) override;
};
} // namespace atmos::ui
