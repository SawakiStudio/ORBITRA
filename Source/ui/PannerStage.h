#pragma once

#include "PluginProcessor.h"
#include "ui/AtmosLookAndFeel.h"

#include <memory>

namespace atmos::ui
{
class ElevationGauge final : public juce::Component,
                             public juce::SettableTooltipClient
{
public:
    explicit ElevationGauge (AtmosPannerAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    AtmosPannerAudioProcessor& audioProcessor;
    float trackLeftX = 26.0f;
    float trackTopY = 34.0f;
    float trackBottomY = 200.0f;
    bool dragging = false;

    float yForElevation (float elevationDeg) const noexcept;
    float elevationForY (float y) const noexcept;
    void updateElevationFromMouse (float y, bool beginAndEndGestures);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ElevationGauge)
};

struct StageCamera
{
    Vec3 position, forward, right, up;
    float focal = 500.0f;
    juce::Point<float> centre;
};

/** The main spatial stage: a rotatable 3D room with live object, speaker
    positions, motion trail and direct manipulation.
*/
class PannerStage final : public juce::Component,
                          public juce::SettableTooltipClient
{
public:
    explicit PannerStage (AtmosPannerAudioProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&,
                         const juce::MouseWheelDetails&) override;

    void refresh();

private:
    AtmosPannerAudioProcessor& audioProcessor;
    ElevationGauge elevationGauge;

    juce::Rectangle<float> viewRect;
    float cameraYawDeg = 24.0f;
    float cameraPitchDeg = 22.0f;
    float cameraDistance = 9.4f;
    bool draggingObject = false;
    bool draggingCamera = false;
    juce::Point<float> dragStartPosition;
    float dragStartYawDeg = 24.0f;
    float dragStartPitchDeg = 22.0f;
    Vec3 dragDirection {};
    float dragStartBaseAzimuth = 0.0f;
    float dragStartBaseElevation = 0.0f;
    float dragStartObjectAzimuth = 0.0f;
    float dragStartObjectElevation = 0.0f;
    float dragSphereRadius = displayRadius;

    static constexpr float gaugeWidth = 82.0f;
    static constexpr float roomHalfExtent = 2.6f;
    static constexpr float earHeight = 1.25f;
    static constexpr float displayRadius = 2.35f;
    static constexpr float ceilingHeight = 3.68f;
    static constexpr float orbitTargetHeight = 1.84f;

    float radialNormForDistance (float distanceM) const noexcept;
    StageCamera cameraForView() const noexcept;
    Vec3 worldForSpatial (const SpatialPosition&) const noexcept;
    Vec3 worldForSpeaker (const SpeakerInfo&) const noexcept;
    bool isNearObject (juce::Point<float>) const noexcept;
    void updateObjectFromMouse (juce::Point<float>);
    void resetPositionToCentre();
    void resetCamera();
    void drawStage3D (juce::Graphics&, const StageCamera&);
    void drawRoom (juce::Graphics&, const StageCamera&);
    void drawFloorGrid (juce::Graphics&, const StageCamera&);
    void drawTrail (juce::Graphics&, const StageCamera&);
    void drawSpeakers (juce::Graphics&, const StageCamera&);
    void drawListener (juce::Graphics&, const StageCamera&);
    void drawObject (juce::Graphics&, const StageCamera&);
    void drawGaugeWell (juce::Graphics&);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PannerStage)
};
} // namespace atmos::ui
