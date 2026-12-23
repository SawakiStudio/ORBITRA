#include "AtmosLookAndFeel.h"
#include <OrbitraBrand.h>

namespace atmos::ui
{
juce::Font makeFont (float height, bool bold, bool monospaced, float tracking)
{
    const auto loadFace = [] (const char* bytes, int count, float weight)
    {
        auto face = juce::Typeface::createSystemTypefaceFor (bytes, (size_t)count);
        const juce::FontVariableSetting settings[] { { "wght", weight } };
        if (face != nullptr)
            if (auto variant = face->cloneWithVariableSettings (settings)) return variant;
        return face;
    };
    using namespace OrbitraBrand;
    static const auto body = loadFace (Archivo_ttf, Archivo_ttfSize, 490.f);
    static const auto heading = loadFace (Archivo_ttf, Archivo_ttfSize, 660.f);
    static const auto digits = loadFace (JetBrainsMono_ttf, JetBrainsMono_ttfSize, 570.f);
    const auto face = monospaced ? digits : (bold ? heading : body);
    const float size = height < 10 ? 12.2f : height < 13 ? height+2.6f : height < 19 ? height+2.f : height;
    auto options = juce::FontOptions (face).withHeight (size);
    if (tracking != 0.0f)
        options = options.withKerningFactor (tracking*.62f);
    return juce::Font (options);
}

void drawCard (juce::Graphics& g, juce::Rectangle<float> bounds, float corner)
{
    const auto top = colours::panelTop;
    const auto bottom = colours::panelBottom;
    juce::ColourGradient gradient (top, bounds.getX(), bounds.getY(),
                                   bottom, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (bounds, corner);

    // A cool top-edge glint makes the panels read as physical surfaces rather
    // than flat dark rectangles.
    juce::Path highlight;
    highlight.startNewSubPath (bounds.getX() + corner, bounds.getY() + 1.0f);
    highlight.lineTo (bounds.getRight() - corner, bounds.getY() + 1.0f);
    g.setColour (juce::Colour (0x26d7af6f));
    g.strokePath (highlight, juce::PathStrokeType (1.0f));

    g.setColour (colours::border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), corner, 1.0f);
}

void drawCaption (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                  juce::Colour colour, float height)
{
    g.setColour (colour);
    g.setFont (makeFont (juce::jmax (11.5f, height), true, false, 0.08f));
    g.drawText (text, area, juce::Justification::centredLeft, false);
}

void drawPill (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text,
               juce::Colour fill, juce::Colour textColour, float fontHeight)
{
    g.setColour (fill);
    g.fillRoundedRectangle (area, area.getHeight() * 0.5f);
    g.setColour (textColour);
    g.setFont (makeFont (fontHeight, true, false, 0.10f));
    g.drawText (text, area, juce::Justification::centred, false);
}

AtmosLookAndFeel::AtmosLookAndFeel()
    : juce::LookAndFeel_V4()
{
    juce::LookAndFeel_V4::ColourScheme scheme (
        colours::backgroundTop,     // windowBackground
        colours::panelRaised,       // widgetBackground
        colours::panelTop,          // menuBackground
        colours::border,            // outline
        colours::text,              // defaultText
        colours::panelRaised,       // defaultFill
        colours::backgroundTop,     // highlightedText
        colours::teal,              // highlightedFill
        colours::text);             // menuText
    setColourScheme (scheme);
    setDefaultSansSerifTypeface (makeFont (14).getTypefacePtr());

    setColour (juce::PopupMenu::backgroundColourId, colours::panelTop);
    setColour (juce::PopupMenu::textColourId, colours::text);
    setColour (juce::PopupMenu::headerTextColourId, colours::dim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::teal);
    setColour (juce::PopupMenu::highlightedTextColourId, colours::backgroundTop);
    setColour (juce::ComboBox::backgroundColourId, colours::panelRaised);
    setColour (juce::ComboBox::textColourId, colours::text);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::arrowColourId, colours::teal);
    setColour (juce::Slider::rotarySliderOutlineColourId, colours::border);
    setColour (juce::Slider::rotarySliderFillColourId, colours::teal);
    setColour (juce::Slider::trackColourId, colours::teal);
    setColour (juce::Slider::backgroundColourId, colours::borderSoft);
    setColour (juce::Slider::thumbColourId, colours::text);
    setColour (juce::Label::textColourId, colours::text);
    setColour (juce::TextButton::buttonColourId, colours::panelRaised);
    setColour (juce::TextButton::buttonOnColourId, colours::tealDim);
    setColour (juce::TextButton::textColourOffId, colours::text);
    setColour (juce::TextButton::textColourOnId, colours::backgroundTop);
    setColour (juce::TooltipWindow::backgroundColourId, colours::panelTop);
    setColour (juce::TooltipWindow::textColourId, colours::text);
    setColour (juce::TooltipWindow::outlineColourId, colours::border);
}

void AtmosLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height,
                                     bool isButtonDown, int, int, int, int,
                                     juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
    const auto hovering = box.isMouseOver (true);
    auto background = box.findColour (juce::ComboBox::backgroundColourId);
    if (isButtonDown)
        background = colours::tealDim.withAlpha (0.45f);
    else if (hovering)
        background = background.brighter (0.12f);

    g.setColour (background);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (isButtonDown ? colours::teal : colours::border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);

    const auto arrowCentre = juce::Point<float> ((float) width - 17.0f, (float) height * 0.5f);
    juce::Path arrow;
    arrow.startNewSubPath (arrowCentre.x - 4.0f, arrowCentre.y - 2.0f);
    arrow.lineTo (arrowCentre.x, arrowCentre.y + 2.0f);
    arrow.lineTo (arrowCentre.x + 4.0f, arrowCentre.y - 2.0f);
    g.setColour (box.isEnabled() ? colours::teal : colours::dim);
    g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
}

juce::Font AtmosLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return makeFont (12.5f, true, false, 0.015f);
}

void AtmosLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (12, 1, box.getWidth() - 36, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

juce::Font AtmosLookAndFeel::getPopupMenuFont()
{
    return makeFont (13.0f, false);
}

void AtmosLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float, float,
                                         juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal)
    {
        juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos,
                                                sliderPos, sliderPos, style, slider);
        return;
    }

    const auto left = (float) x + 7.0f;
    const auto right = (float) (x + width) - 7.0f;
    const auto midY = (float) y + (float) height * 0.5f;
    const auto trackHeight = 5.0f;
    const auto enabled = slider.isEnabled();
    const auto roundedTrack = juce::Rectangle<float> (left, midY - trackHeight * 0.5f,
                                                      juce::jmax (1.0f, right - left), trackHeight);

    g.setColour (colours::borderSoft);
    g.fillRoundedRectangle (roundedTrack, trackHeight * 0.5f);

    const auto filledRight = juce::jlimit (left, right, sliderPos);
    const float origin = slider.getMinimum() < 0 ? (left+right)*.5f : left;
    const auto fillArea = roundedTrack.withLeft (juce::jmin (origin,filledRight)).withRight (juce::jmax (origin,filledRight));
    if (fillArea.getWidth() > 0.5f)
    {
        g.setColour (enabled ? colours::teal.withAlpha (0.30f) : colours::dim.withAlpha (0.25f));
        g.fillRoundedRectangle (fillArea.expanded (0.0f, 3.0f),
                                trackHeight * 0.5f + 3.0f);
        g.setColour (enabled ? colours::teal : colours::dim);
        g.fillRoundedRectangle (fillArea, trackHeight * 0.5f);
    }

    // A fine tick on either side of the active range keeps the control legible
    // without turning it into a 1980s fader.
    g.setColour (colours::dim.withAlpha (0.35f));
    for (int i = 0; i <= 4; ++i)
    {
        const auto tickX = left + (right - left) * (float) i / 4.0f;
        g.drawLine (tickX, midY + 7.0f, tickX, midY + 10.0f, 1.0f);
    }

    const auto thumb = juce::Point<float> (juce::jlimit (left, right, sliderPos), midY);
    g.setColour (colours::teal.withAlpha (enabled ? 0.16f : 0.06f));
    g.fillEllipse (thumb.x - 10.0f, thumb.y - 10.0f, 20.0f, 20.0f);
    g.setColour (enabled ? colours::text : colours::dim);
    g.fillEllipse (thumb.x - 6.0f, thumb.y - 6.0f, 12.0f, 12.0f);
    g.setColour (enabled ? colours::teal : colours::dim);
    g.drawEllipse (thumb.x - 6.0f, thumb.y - 6.0f, 12.0f, 12.0f, 2.0f);
}

void AtmosLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPosProportional, float rotaryStartAngle,
                                         float rotaryEndAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height)
                            .reduced (3.0f);
    const auto centre = bounds.getCentre();
    const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 3.0f;
    const auto angle = rotaryStartAngle
                     + juce::jlimit (0.0f, 1.0f, sliderPosProportional)
                           * (rotaryEndAngle - rotaryStartAngle);
    const auto enabled = slider.isEnabled();

    // Tick marks give the knob a calibrated, instrument-like appearance.
    for (int i = 0; i <= 12; ++i)
    {
        const auto tickAngle = rotaryStartAngle
                             + (rotaryEndAngle - rotaryStartAngle) * (float) i / 12.0f;
        const auto direction = juce::Point<float> (std::sin (tickAngle), -std::cos (tickAngle));
        const auto inner = centre + direction * (radius - 8.0f);
        const auto outer = centre + direction * (radius - 4.5f);
        g.setColour ((enabled ? colours::dim : colours::dim.withAlpha (0.5f)).withAlpha (0.43f));
        g.drawLine ({ inner, outer }, 1.0f);
    }

    const auto arcRadius = radius - 3.0f;
    const auto arcBounds = juce::Rectangle<float> (centre.x - arcRadius, centre.y - arcRadius,
                                                   arcRadius * 2.0f, arcRadius * 2.0f);

    juce::Path backgroundArc;
    backgroundArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                 rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (colours::borderSoft);
    g.strokePath (backgroundArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));

    juce::Path valueArc;
    valueArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                            rotaryStartAngle, angle, true);
    if (enabled)
    {
        g.setColour (colours::teal.withAlpha (0.16f));
        g.strokePath (valueArc, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
    }
    g.setColour (enabled ? colours::teal : colours::dim);
    g.strokePath (valueArc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));

    const auto bodyRadius = radius * 0.70f;
    juce::ColourGradient bodyGradient (colours::panelRaised.brighter (0.10f),
                                       centre.x, centre.y - bodyRadius,
                                       colours::panelBottom.darker (0.10f),
                                       centre.x, centre.y + bodyRadius, false);
    g.setGradientFill (bodyGradient);
    g.fillEllipse (centre.x - bodyRadius, centre.y - bodyRadius,
                   bodyRadius * 2.0f, bodyRadius * 2.0f);
    g.setColour (colours::border.withAlpha (0.9f));
    g.drawEllipse (centre.x - bodyRadius, centre.y - bodyRadius,
                   bodyRadius * 2.0f, bodyRadius * 2.0f, 1.0f);

    // Pointer.
    const auto pointerDirection = juce::Point<float> (std::sin (angle), -std::cos (angle));
    const auto pointerStart = centre + pointerDirection * (bodyRadius * 0.30f);
    const auto pointerEnd = centre + pointerDirection * (bodyRadius * 0.70f);
    g.setColour (enabled ? colours::teal : colours::dim);
    g.drawLine ({ pointerStart, pointerEnd }, 3.0f);
    g.setColour (enabled ? colours::teal.withAlpha (0.22f) : juce::Colours::transparentBlack);
    g.fillEllipse (centre.x - 5.0f, centre.y - 5.0f, 10.0f, 10.0f);
    g.setColour (colours::text.withAlpha (enabled ? 0.9f : 0.3f));
    g.fillEllipse (centre.x - 2.6f, centre.y - 2.6f, 5.2f, 5.2f);
}

juce::Font AtmosLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return makeFont (11.5f, true, false, 0.055f);
}

void AtmosLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                             const juce::Colour& backgroundColour,
                                             bool shouldDrawButtonAsHighlighted,
                                             bool shouldDrawButtonAsDown)
{
    auto fill = backgroundColour;
    if (shouldDrawButtonAsDown)
        fill = fill.brighter (0.16f);
    else if (shouldDrawButtonAsHighlighted)
        fill = fill.brighter (0.08f);
    if (! button.isEnabled())
        fill = fill.withAlpha (0.35f);

    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    if (button.isEnabled() && (button.getToggleState() || backgroundColour == colours::teal))
    {
        juce::ColourGradient brass (colours::teal, bounds.getX(), 0, juce::Colour (0xffe3ba75), bounds.getRight(), bounds.getHeight(), false);
        brass.addColour (0.42, juce::Colour (shouldDrawButtonAsHighlighted ? 0xffffedbc : 0xfff8d797));
        g.setGradientFill (brass);
    }
    else g.setColour (fill);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (shouldDrawButtonAsHighlighted ? colours::teal.withAlpha (0.65f) : colours::border);
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);
}

void AtmosLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                       bool shouldDrawButtonAsHighlighted,
                                       bool shouldDrawButtonAsDown)
{
    juce::ignoreUnused (shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.setColour (button.findColour (button.getToggleState() ? juce::TextButton::textColourOnId
                                                            : juce::TextButton::textColourOffId)
                     .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (4, 0),
                      juce::Justification::centred, 1, 0.85f);
}
} // namespace atmos::ui
