#include "PannerStage.h"

#include <cmath>

namespace atmos::ui
{
namespace
{
float rawParameter (const AtmosPannerAudioProcessor& processor, const char* id)
{
    if (const auto* value = processor.apvts.getRawParameterValue (id))
        return value->load (std::memory_order_relaxed);
    return 0.0f;
}


void drawSmallChevron (juce::Graphics& g, juce::Point<float> centre, float size,
                       juce::Colour colour, bool up)
{
    juce::Path p;
    p.startNewSubPath (centre.x - size, centre.y + (up ? size * 0.4f : -size * 0.4f));
    p.lineTo (centre.x, centre.y + (up ? -size * 0.5f : size * 0.5f));
    p.lineTo (centre.x + size, centre.y + (up ? size * 0.4f : -size * 0.4f));
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded));
}

Vec3 addVec (const Vec3& a, const Vec3& b) noexcept
{
    return { a.x + b.x, a.y + b.y, a.z + b.z };
}

Vec3 subtractVec (const Vec3& a, const Vec3& b) noexcept
{
    return { a.x - b.x, a.y - b.y, a.z - b.z };
}

Vec3 multiplyVec (const Vec3& a, float scalar) noexcept
{
    return { a.x * scalar, a.y * scalar, a.z * scalar };
}

float dotVec (const Vec3& a, const Vec3& b) noexcept
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 crossVec (const Vec3& a, const Vec3& b) noexcept
{
    return { a.y * b.z - a.z * b.y,
             a.z * b.x - a.x * b.z,
             a.x * b.y - a.y * b.x };
}

Vec3 normalizeVec (const Vec3& a) noexcept
{
    const auto length = std::sqrt (dotVec (a, a));
    return length > 1.0e-7f ? multiplyVec (a, 1.0f / length) : Vec3 {};
}

bool projectWithCamera (const StageCamera& camera, const Vec3& point,
                        juce::Point<float>& screenPoint,
                        float& depth) noexcept
{
    const auto relative = subtractVec (point, camera.position);
    depth = dotVec (relative, camera.forward);
    if (depth <= 0.06f)
        return false;

    const auto scale = camera.focal / depth;
    screenPoint = { camera.centre.x + dotVec (relative, camera.right) * scale,
                    camera.centre.y - dotVec (relative, camera.up) * scale };
    return true;
}

/** Filled floor polygon point from the room's four floor corners. */
void drawProjectedFace (juce::Graphics& g, const StageCamera& camera,
                        const Vec3* corners, int count, juce::Colour colour)
{
    juce::Path path;
    bool first = true;
    for (int i = 0; i < count; ++i)
    {
        juce::Point<float> p;
        float depth = 0.0f;
        if (! projectWithCamera (camera, corners[i], p, depth))
            return;
        if (first)
            path.startNewSubPath (p);
        else
            path.lineTo (p);
        first = false;
    }
    path.closeSubPath();
    g.setColour (colour);
    g.fillPath (path);
}
} // namespace

// ============================================================================
// ElevationGauge
// ============================================================================
ElevationGauge::ElevationGauge (AtmosPannerAudioProcessor& p)
    : audioProcessor (p)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setTooltip ("Drag vertically to set the elevation of the motion centre.");
}

void ElevationGauge::resized()
{
    trackLeftX = 24.0f;
    trackTopY = 32.0f;
    trackBottomY = juce::jmax (trackTopY + 40.0f, (float) getHeight() - 24.0f);
}

float ElevationGauge::yForElevation (float elevationDeg) const noexcept
{
    const auto normalised = juce::jlimit (0.0f, 1.0f, elevationDeg / kMaxElevation);
    return trackBottomY - (trackBottomY - trackTopY) * normalised;
}

float ElevationGauge::elevationForY (float y) const noexcept
{
    const auto normalised = 1.0f - (y - trackTopY) / (trackBottomY - trackTopY);
    return juce::jlimit (kMinElevation, kMaxElevation, normalised * kMaxElevation);
}

void ElevationGauge::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawCaption (g, "ELEV", { 0.0f, 6.0f, 48.0f, 14.0f }, colours::muted, 8.5f);

    const auto elevation = rawParameter (audioProcessor, paramIds::elevation);
    const auto handleY = yForElevation (elevation);
    const auto trackWidth = 5.0f;

    // Track.
    g.setColour (colours::borderSoft);
    g.fillRoundedRectangle (trackLeftX - trackWidth * 0.5f, trackTopY, trackWidth,
                            trackBottomY - trackTopY, trackWidth * 0.5f);

    // Filled section, bottom (0°) to handle.
    const auto fillTop = handleY;
    if (trackBottomY > fillTop + 0.5f)
    {
        juce::ColourGradient fillGradient (colours::tealDim.withAlpha (0.55f),
                                           trackLeftX, trackTopY,
                                           colours::teal, trackLeftX, trackBottomY, false);
        g.setGradientFill (fillGradient);
        g.fillRoundedRectangle (trackLeftX - trackWidth * 0.5f, fillTop, trackWidth,
                                trackBottomY - fillTop, trackWidth * 0.5f);
    }

    // Ticks and labels.
    for (const int value : { 0, 30, 60, 90 })
    {
        const auto y = yForElevation ((float) value);
        g.setColour (colours::dim.withAlpha (value == 0 ? 0.8f : 0.55f));
        g.drawLine (trackLeftX + 5.0f, y, trackLeftX + 9.0f, y, 1.0f);
        g.setColour (value == 0 ? colours::muted : colours::dim);
        g.setFont (makeFont (8.3f, false, true));
        g.drawText (juce::String (value) + juce::String::fromUTF8 ("\u00b0"),
                    juce::Rectangle<float> (trackLeftX + 12.0f, y - 7.0f, 34.0f, 14.0f),
                    juce::Justification::centredLeft, false);
    }

    // Handle glow and thumb.
    g.setColour (colours::teal.withAlpha (0.16f));
    g.fillEllipse (trackLeftX - 13.0f, handleY - 13.0f, 26.0f, 26.0f);
    g.setColour (colours::teal.withAlpha (0.28f));
    g.drawEllipse (trackLeftX - 10.0f, handleY - 10.0f, 20.0f, 20.0f, 1.5f);
    g.setColour (colours::text);
    g.fillEllipse (trackLeftX - 6.0f, handleY - 6.0f, 12.0f, 12.0f);
    g.setColour (colours::teal);
    g.drawEllipse (trackLeftX - 6.0f, handleY - 6.0f, 12.0f, 12.0f, 2.0f);

    // A tiny head/horizon pointer beneath the scale makes the 0° baseline
    // readable at a glance.
    g.setColour (colours::dim);
    g.setFont (makeFont (8.0f, true, false, 0.07f));
    g.drawText ("EAR", juce::Rectangle<float> (0.0f, bounds.getBottom() - 14.0f,
                                               bounds.getWidth(), 12.0f),
                juce::Justification::centred, false);
}

void ElevationGauge::updateElevationFromMouse (float y, bool beginAndEndGestures)
{
    const auto value = elevationForY (y);
    if (auto* parameter = audioProcessor.apvts.getParameter (paramIds::elevation))
    {
        const auto normalised = parameter->getNormalisableRange().convertTo0to1 (value);
        if (beginAndEndGestures)
            parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (normalised);
        if (beginAndEndGestures)
            parameter->endChangeGesture();
    }
    repaint();
}

void ElevationGauge::mouseDown (const juce::MouseEvent& event)
{
    if (event.getNumberOfClicks() >= 2)
    {
        updateElevationFromMouse (yForElevation (0.0f), true);
        return;
    }

    dragging = true;
    if (auto* parameter = audioProcessor.apvts.getParameter (paramIds::elevation))
        parameter->beginChangeGesture();
    updateElevationFromMouse (event.position.y, false);
}

void ElevationGauge::mouseDrag (const juce::MouseEvent& event)
{
    if (dragging)
        updateElevationFromMouse (event.position.y, false);
}

void ElevationGauge::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;
    dragging = false;
    if (auto* parameter = audioProcessor.apvts.getParameter (paramIds::elevation))
        parameter->endChangeGesture();
}

// ============================================================================
// PannerStage — rotatable 3D room
// ============================================================================
PannerStage::PannerStage (AtmosPannerAudioProcessor& p)
    : audioProcessor (p), elevationGauge (p)
{
    addAndMakeVisible (elevationGauge);
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    setTooltip ("Drag the gold object to move it in 3D. Drag empty space to orbit the room. "
                "Scroll to zoom. Double-click empty space to reset the view; "
                "double-click the object to centre it.");
}

void PannerStage::resized()
{
    const auto w = (float) getWidth();
    const auto h = (float) getHeight();
    const auto headerHeight = 46.0f;
    const auto bottomPadding = 30.0f;
    const auto gaugeGap = 10.0f;
    const auto gaugeX = w - gaugeWidth - 12.0f;
    const auto sideWidth = gaugeX - gaugeGap;
    const auto availableHeight = juce::jmax (120.0f, h - headerHeight - bottomPadding);

    viewRect = { 6.0f, headerHeight - 2.0f,
                 juce::jmax (120.0f, sideWidth - 6.0f),
                 juce::jmax (120.0f, availableHeight + 2.0f) };

    elevationGauge.setBounds (juce::Rectangle<int> ((int) gaugeX, (int) (headerHeight + 4.0f),
                                                    (int) gaugeWidth,
                                                    (int) juce::jmax (130.0f, availableHeight - 8.0f)));
}

float PannerStage::radialNormForDistance (float distanceM) const noexcept
{
    const auto d = juce::jlimit (kMinDistance, kMaxDistance, distanceM);
    return 0.20f + 0.80f * std::log (d / kMinDistance) / std::log (kMaxDistance / kMinDistance);
}

StageCamera PannerStage::cameraForView() const noexcept
{
    auto rect = viewRect;
    if (rect.getWidth() < 20.0f || rect.getHeight() < 20.0f)
        rect = getLocalBounds().toFloat();

    StageCamera camera;
    const auto yaw = cameraYawDeg * kDegToRad;
    const auto pitch = cameraPitchDeg * kDegToRad;
    const Vec3 target { 0.0f, 0.0f, orbitTargetHeight };
    // The camera starts behind the listener looking forward: that keeps +X on
    // screen right, matching the azimuth convention (+90 deg = right).
    const Vec3 orbitDirection { std::sin (yaw) * std::cos (pitch),
                                -std::cos (yaw) * std::cos (pitch),
                                std::sin (pitch) };
    camera.position = addVec (target, multiplyVec (orbitDirection, cameraDistance));
    camera.forward = normalizeVec (subtractVec (target, camera.position));
    camera.right = normalizeVec (crossVec (camera.forward, Vec3 { 0.0f, 0.0f, 1.0f }));
    camera.up = crossVec (camera.right, camera.forward);
    camera.focal = juce::jmax (120.0f, juce::jmin (rect.getWidth(), rect.getHeight()) * 1.10f);
    camera.centre = rect.getCentre();
    return camera;
}

Vec3 PannerStage::worldForSpatial (const SpatialPosition& position) const noexcept
{
    const auto direction = directionFromAngles (position.azimuthDeg,
                                                clampValue (position.elevationDeg,
                                                            0.0f, kMaxElevation));
    const auto radius = radialNormForDistance (position.distanceM) * displayRadius;
    return { direction.x * radius,
             direction.y * radius,
             earHeight + direction.z * radius };
}

Vec3 PannerStage::worldForSpeaker (const SpeakerInfo& speaker) const noexcept
{
    const auto direction = directionFromAngles (speaker.azimuthDeg, speaker.elevationDeg);
    return { direction.x * displayRadius,
             direction.y * displayRadius,
             earHeight + direction.z * displayRadius };
}

bool PannerStage::isNearObject (juce::Point<float> position) const noexcept
{
    const auto camera = cameraForView();
    const SpatialPosition live { audioProcessor.live.azimuth.load (std::memory_order_relaxed),
                                 audioProcessor.live.elevation.load (std::memory_order_relaxed),
                                 audioProcessor.live.distance.load (std::memory_order_relaxed) };
    juce::Point<float> screenPoint;
    float depth = 0.0f;
    if (! projectWithCamera (camera, worldForSpatial (live), screenPoint, depth))
        return false;
    return position.getDistanceFrom (screenPoint) <= 28.0f;
}

void PannerStage::updateObjectFromMouse (juce::Point<float> position)
{
    const auto camera = cameraForView();
    const auto horizontal = (position.x - camera.centre.x) / camera.focal;
    const auto vertical = -(position.y - camera.centre.y) / camera.focal;
    const auto ray = normalizeVec (addVec (camera.forward,
                                           addVec (multiplyVec (camera.right, horizontal),
                                                   multiplyVec (camera.up, vertical))));
    const Vec3 sphereCentre { 0.0f, 0.0f, earHeight };
    const auto sphereRadius = dragSphereRadius;

    const auto originToCentre = subtractVec (camera.position, sphereCentre);
    const auto b = dotVec (originToCentre, ray);
    const auto c = dotVec (originToCentre, originToCentre) - sphereRadius * sphereRadius;
    const auto discriminant = b * b - c;

    bool found = false;
    Vec3 hit;
    if (discriminant >= 0.0f)
    {
        const auto root = std::sqrt (discriminant);
        const auto nearT = -b - root;
        const auto farT = -b + root;
        if (nearT > 0.0f && farT > 0.0f)
        {
            const auto nearHit = addVec (camera.position, multiplyVec (ray, nearT));
            const auto farHit = addVec (camera.position, multiplyVec (ray, farT));
            const auto nearDirection = normalizeVec (subtractVec (nearHit, sphereCentre));
            const auto farDirection = normalizeVec (subtractVec (farHit, sphereCentre));
            // A pointer ray crosses the sphere twice. Pick the hemisphere the
            // object is currently on, otherwise clicking the visible object
            // would jump to the opposite side of the sphere.
            if (dotVec (farDirection, dragDirection) > dotVec (nearDirection, dragDirection))
            {
                hit = farHit;
                dragDirection = farDirection;
            }
            else
            {
                hit = nearHit;
                dragDirection = nearDirection;
            }
            found = true;
        }
        else if (nearT > 0.0f || farT > 0.0f)
        {
            const auto t = nearT > 0.0f ? nearT : farT;
            hit = addVec (camera.position, multiplyVec (ray, t));
            dragDirection = normalizeVec (subtractVec (hit, sphereCentre));
            found = true;
        }
    }

    if (! found)
    {
        // The pointer drifted past the silhouette: take the sphere point
        // nearest to the pointer ray so dragging still feels continuous.
        const auto closestOnRay = addVec (camera.position, multiplyVec (ray, -b));
        const auto fromCentre = subtractVec (closestOnRay, sphereCentre);
        const auto fromCentreLength = std::sqrt (dotVec (fromCentre, fromCentre));
        if (fromCentreLength < 1.0e-5f)
            return;
        hit = addVec (sphereCentre,
                      multiplyVec (fromCentre, sphereRadius / fromCentreLength));
        dragDirection = normalizeVec (subtractVec (hit, sphereCentre));
    }

    const auto relative = subtractVec (hit, sphereCentre);
    const auto pointerAzimuth = std::atan2 (relative.x, relative.y) * kRadToDeg;
    const auto pointerElevation = std::asin (juce::jlimit (
         -1.0f, 1.0f, relative.z / juce::jmax (0.001f, sphereRadius))) * kRadToDeg;

    // Move the base position by the same delta as the object. In manual mode
    // base and object coincide; in AUTO mode this drags the whole motion
    // shape instead of making the object jump to the pointer.
    const auto baseAzimuth = wrapAzimuth (dragStartBaseAzimuth
        + wrapAzimuth (pointerAzimuth - dragStartObjectAzimuth));
    const auto baseElevation = juce::jlimit (
        kMinElevation, kMaxElevation,
        dragStartBaseElevation + pointerElevation - dragStartObjectElevation);

    if (auto* azParam = audioProcessor.apvts.getParameter (paramIds::azimuth))
        azParam->setValueNotifyingHost (
            azParam->getNormalisableRange().convertTo0to1 (baseAzimuth));
    if (auto* elevationParam = audioProcessor.apvts.getParameter (paramIds::elevation))
        elevationParam->setValueNotifyingHost (
            elevationParam->getNormalisableRange().convertTo0to1 (baseElevation));
}

void PannerStage::resetPositionToCentre()
{
    struct Target { const char* id; float value; };
    const Target targets[] = {
        { paramIds::azimuth, 0.0f },
        { paramIds::elevation, 0.0f },
        { paramIds::distance, defaults::distance }
    };
    for (const auto& target : targets)
    {
        if (auto* parameter = audioProcessor.apvts.getParameter (target.id))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (
                parameter->getNormalisableRange().convertTo0to1 (target.value));
            parameter->endChangeGesture();
        }
    }
}

void PannerStage::resetCamera()
{
    cameraYawDeg = 24.0f;
    cameraPitchDeg = 22.0f;
    cameraDistance = 9.4f;
    repaint();
}

void PannerStage::mouseDown (const juce::MouseEvent& event)
{
    if (! viewRect.contains (event.position))
        return;

    if (isNearObject (event.position))
    {
        if (event.getNumberOfClicks() >= 2)
        {
            resetPositionToCentre();
            return;
        }

        draggingObject = true;
        dragStartPosition = event.position;
        if (auto* azParam = audioProcessor.apvts.getParameter (paramIds::azimuth))
            azParam->beginChangeGesture();
        if (auto* elevationParam = audioProcessor.apvts.getParameter (paramIds::elevation))
            elevationParam->beginChangeGesture();
        const SpatialPosition live {
            audioProcessor.live.azimuth.load (std::memory_order_relaxed),
            audioProcessor.live.elevation.load (std::memory_order_relaxed),
            audioProcessor.live.distance.load (std::memory_order_relaxed)
        };
        dragStartBaseAzimuth = rawParameter (audioProcessor, paramIds::azimuth);
        dragStartBaseElevation = rawParameter (audioProcessor, paramIds::elevation);
        dragStartObjectAzimuth = live.azimuthDeg;
        dragStartObjectElevation = live.elevationDeg;
        dragSphereRadius = radialNormForDistance (live.distanceM) * displayRadius;
        dragDirection = normalizeVec (
            subtractVec (worldForSpatial (live), Vec3 { 0.0f, 0.0f, earHeight }));
        updateObjectFromMouse (event.position);
        return;
    }

    if (event.getNumberOfClicks() >= 2)
    {
        resetCamera();
        return;
    }

    draggingCamera = true;
    dragStartPosition = event.position;
    dragStartYawDeg = cameraYawDeg;
    dragStartPitchDeg = cameraPitchDeg;
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void PannerStage::mouseDrag (const juce::MouseEvent& event)
{
    if (draggingObject)
    {
        updateObjectFromMouse (event.position);
        return;
    }

    if (draggingCamera)
    {
        const auto delta = event.position - dragStartPosition;
        cameraYawDeg = dragStartYawDeg - delta.x * 0.32f;
        cameraPitchDeg = juce::jlimit (4.0f, 70.0f,
                                       dragStartPitchDeg + delta.y * 0.24f);
        repaint();
    }
}

void PannerStage::mouseUp (const juce::MouseEvent&)
{
    if (draggingObject)
    {
        draggingObject = false;
        if (auto* azParam = audioProcessor.apvts.getParameter (paramIds::azimuth))
            azParam->endChangeGesture();
        if (auto* elevationParam = audioProcessor.apvts.getParameter (paramIds::elevation))
            elevationParam->endChangeGesture();
    }
    if (draggingCamera)
    {
        draggingCamera = false;
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
    }
}

void PannerStage::mouseMove (const juce::MouseEvent& event)
{
    if (! viewRect.contains (event.position))
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        return;
    }
    setMouseCursor (isNearObject (event.position)
                        ? juce::MouseCursor::PointingHandCursor
                        : juce::MouseCursor::CrosshairCursor);
}

void PannerStage::mouseExit (const juce::MouseEvent&)
{
    if (! draggingObject && ! draggingCamera)
        setMouseCursor (juce::MouseCursor::NormalCursor);
}

void PannerStage::mouseWheelMove (const juce::MouseEvent&,
                                  const juce::MouseWheelDetails& wheel)
{
    cameraDistance = juce::jlimit (5.4f, 14.0f,
                                   cameraDistance * std::exp (-wheel.deltaY * 0.14f));
    repaint();
}

void PannerStage::refresh()
{
    repaint();
    elevationGauge.repaint();
}

void PannerStage::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawCard (g, bounds);

    // Header.
    drawCaption (g, "SOUND FIELD", { 22.0f, 13.0f, 150.0f, 22.0f }, colours::text, 14.0f);
    drawCaption (g, audioProcessor.live.stereoInput.load()
                        ? "3D ROOM / STEREO L+R"
                        : "3D ROOM / DRAG EMPTY TO ORBIT",
                 { 148.0f, 17.0f, 250.0f, 16.0f }, colours::muted, 8.4f);

    const auto activeLayout = audioProcessor.live.activeLayout.load (std::memory_order_relaxed);
    const auto modeText = juce::String (getLayoutInfo (activeLayout).name);
    const auto badge = juce::Rectangle<float> ((float) getWidth() - gaugeWidth - 90.0f, 13.0f,
                                               78.0f, 22.0f);
    drawPill (g, badge, modeText, colours::teal.withAlpha (0.10f),
              colours::teal, 8.5f);

    drawGaugeWell (g);
    const auto camera = cameraForView();
    drawStage3D (g, camera);

    // Footer hint.
    const auto hint = "Drag to rotate   /   Scroll to zoom   /   Double-click room to reset";
    g.setColour (colours::dim);
    g.setFont (makeFont (7.8f, true, false, 0.04f));
    g.drawText (hint,
                juce::Rectangle<float> (22.0f, (float) getHeight() - 25.0f,
                                        (float) getWidth() - gaugeWidth - 46.0f, 15.0f),
                juce::Justification::centredLeft, false);
}

void PannerStage::drawGaugeWell (juce::Graphics& g)
{
    juce::Rectangle<float> well ((float) getWidth() - gaugeWidth - 14.0f,
                                 52.0f, gaugeWidth + 2.0f,
                                 (float) getHeight() - 86.0f);
    g.setColour (juce::Colour (0x24163444));
    g.fillRoundedRectangle (well, 9.0f);
    g.setColour (colours::borderSoft.withAlpha (0.7f));
    g.drawRoundedRectangle (well.reduced (0.5f), 9.0f, 1.0f);
}

void PannerStage::drawStage3D (juce::Graphics& g, const StageCamera& camera)
{
    juce::Graphics::ScopedSaveState scopedState (g);
    g.reduceClipRegion (viewRect.toNearestInt());
    drawRoom (g, camera);
    drawFloorGrid (g, camera);
    drawTrail (g, camera);
    drawSpeakers (g, camera);
    drawListener (g, camera);
    drawObject (g, camera);
}

void PannerStage::drawRoom (juce::Graphics& g, const StageCamera& camera)
{
    const auto h = roomHalfExtent;
    const auto top = ceilingHeight;

    // Soft glow behind the room.
    const auto centreWorld = Vec3 { 0.0f, 0.0f, top * 0.48f };
    juce::Point<float> centrePoint;
    float centreDepth = 0.0f;
    if (projectWithCamera (camera, centreWorld, centrePoint, centreDepth))
    {
        const auto glowRadius = juce::jmin (viewRect.getWidth(), viewRect.getHeight()) * 0.46f;
        juce::ColourGradient glow (colours::teal.withAlpha (0.055f),
                                   centrePoint.x, centrePoint.y,
                                   colours::teal.withAlpha (0.0f),
                                   centrePoint.x + glowRadius, centrePoint.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (centrePoint.x - glowRadius, centrePoint.y - glowRadius,
                       glowRadius * 2.0f, glowRadius * 2.0f);
    }

    const Vec3 floor[] = {
        { -h, -h, 0.0f }, { h, -h, 0.0f }, { h, h, 0.0f }, { -h, h, 0.0f }
    };
    const Vec3 ceiling[] = {
        { -h, -h, top }, { h, -h, top }, { h, h, top }, { -h, h, top }
    };
    const Vec3 backWall[] = {
        { -h, -h, 0.0f }, { h, -h, 0.0f }, { h, -h, top }, { -h, -h, top }
    };
    const Vec3 frontWall[] = {
        { -h, h, 0.0f }, { h, h, 0.0f }, { h, h, top }, { -h, h, top }
    };
    const Vec3 leftWall[] = {
        { -h, -h, 0.0f }, { -h, h, 0.0f }, { -h, h, top }, { -h, -h, top }
    };
    const Vec3 rightWall[] = {
        { h, -h, 0.0f }, { h, h, 0.0f }, { h, h, top }, { h, -h, top }
    };

    drawProjectedFace (g, camera, floor, 4, colours::roomWall.withAlpha (0.90f));
    drawProjectedFace (g, camera, ceiling, 4, colours::roomWall.withAlpha (0.26f));
    drawProjectedFace (g, camera, backWall, 4, colours::roomWall.withAlpha (0.57f));
    drawProjectedFace (g, camera, frontWall, 4, colours::roomWall.withAlpha (0.36f));
    drawProjectedFace (g, camera, leftWall, 4, colours::roomWall.withAlpha (0.48f));
    drawProjectedFace (g, camera, rightWall, 4, colours::roomWall.withAlpha (0.48f));

}

void PannerStage::drawFloorGrid (juce::Graphics& g, const StageCamera& camera)
{
    const auto h = roomHalfExtent;
    constexpr int divisions = 8;
    for (int i = 0; i <= divisions; ++i)
    {
        const auto t = -h + 2.0f * h * (float) i / (float) divisions;
        const auto major = (i == divisions / 2);
        juce::Point<float> a, b;
        float da = 0.0f, db = 0.0f;
        if (projectWithCamera (camera, Vec3 { t, -h, 0.0f }, a, da)
            && projectWithCamera (camera, Vec3 { t, h, 0.0f }, b, db))
        {
            g.setColour (colours::roomGrid.withAlpha (major ? 0.70f : 0.42f));
            g.drawLine ({ a, b }, major ? 1.15f : 0.8f);
        }
        if (projectWithCamera (camera, Vec3 { -h, t, 0.0f }, a, da)
            && projectWithCamera (camera, Vec3 { h, t, 0.0f }, b, db))
        {
            g.setColour (colours::roomGrid.withAlpha (major ? 0.70f : 0.42f));
            g.drawLine ({ a, b }, major ? 1.15f : 0.8f);
        }
    }

    // Box edges: low outer glow plus a crisp wire.
    const Vec3 corners[8] = {
        { -h, -h, 0.0f }, { h, -h, 0.0f }, { h, h, 0.0f }, { -h, h, 0.0f },
        { -h, -h, ceilingHeight }, { h, -h, ceilingHeight },
        { h, h, ceilingHeight }, { -h, h, ceilingHeight }
    };
    const int edges[][2] = {
        { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
        { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
        { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
    };
    for (const auto& edge : edges)
    {
        juce::Point<float> a, b;
        float da = 0.0f, db = 0.0f;
        if (! projectWithCamera (camera, corners[edge[0]], a, da)
            || ! projectWithCamera (camera, corners[edge[1]], b, db))
            continue;
        g.setColour (colours::roomWire.withAlpha (0.07f));
        g.drawLine ({ a, b }, 3.2f);
        g.setColour (colours::roomWire.withAlpha (0.78f));
        g.drawLine ({ a, b }, 1.05f);
    }

    // Front / rear floor captions.
    juce::Point<float> frontPoint, rearPoint;
    float depth = 0.0f;
    if (projectWithCamera (camera, Vec3 { 0.0f, h - 0.22f, 0.02f }, frontPoint, depth))
    {
        g.setColour (colours::muted.withAlpha (0.80f));
        g.setFont (makeFont (8.0f, true, false, 0.16f));
        g.drawText ("FRONT", juce::Rectangle<float> (frontPoint.x - 30.0f, frontPoint.y - 7.0f,
                                                     60.0f, 14.0f),
                    juce::Justification::centred, false);
    }
    if (projectWithCamera (camera, Vec3 { 0.0f, -h + 0.22f, 0.02f }, rearPoint, depth))
    {
        g.setColour (colours::dim);
        g.setFont (makeFont (8.0f, true, false, 0.16f));
        g.drawText ("REAR", juce::Rectangle<float> (rearPoint.x - 30.0f, rearPoint.y - 7.0f,
                                                    60.0f, 14.0f),
                    juce::Justification::centred, false);
    }
}

void PannerStage::drawTrail (juce::Graphics& g, const StageCamera& camera)
{
    const auto motion = audioProcessor.activeMotion();
    if (motion <= 0 || motion >= kMotionCount + phraseCount)
        return;

    const auto baseAz = rawParameter (audioProcessor, paramIds::azimuth);
    const auto baseEl = rawParameter (audioProcessor, paramIds::elevation);
    const auto baseDist = rawParameter (audioProcessor, paramIds::distance);
    const auto depth = rawParameter (audioProcessor, paramIds::depth) * 0.01f;
    const SpatialPosition base { baseAz, baseEl, baseDist };

    juce::Path trail;
    bool started = false;
    constexpr int steps = 360;
    for (int i = 0; i <= steps; ++i)
    {
        const auto t = (float) i / (float) steps;
        const auto position = evaluateMotion (motion, t, depth, base);
        const auto world = worldForSpatial (position);
        juce::Point<float> point;
        float pointDepth = 0.0f;
        if (! projectWithCamera (camera, world, point, pointDepth))
            continue;
        if (! started)
        {
            trail.startNewSubPath (point);
            started = true;
        }
        else
        {
            trail.lineTo (point);
        }
    }

    if (started)
    {
        g.setColour (colours::teal.withAlpha (0.055f));
        g.strokePath (trail, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
        g.setColour (colours::teal.withAlpha (0.26f));
        g.strokePath (trail, juce::PathStrokeType (1.25f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    for (const float t : { 0.0f, 0.25f, 0.5f, 0.75f })
    {
        const auto position = evaluateMotion (motion, t, depth, base);
        juce::Point<float> point;
        float pointDepth = 0.0f;
        if (projectWithCamera (camera, worldForSpatial (position), point, pointDepth))
        {
            g.setColour (colours::teal.withAlpha (0.60f));
            g.fillEllipse (point.x - 2.2f, point.y - 2.2f, 4.4f, 4.4f);
        }
    }

    // Motion centre.
    juce::Point<float> basePoint;
    float baseDepth = 0.0f;
    if (projectWithCamera (camera, worldForSpatial (base), basePoint, baseDepth))
    {
        g.setColour (colours::amber.withAlpha (0.50f));
        g.drawEllipse (basePoint.x - 7.0f, basePoint.y - 7.0f, 14.0f, 14.0f, 1.0f);
        g.drawLine (basePoint.x - 10.0f, basePoint.y, basePoint.x - 5.0f, basePoint.y, 1.0f);
        g.drawLine (basePoint.x + 5.0f, basePoint.y, basePoint.x + 10.0f, basePoint.y, 1.0f);
        g.drawLine (basePoint.x, basePoint.y - 10.0f, basePoint.x, basePoint.y - 5.0f, 1.0f);
        g.drawLine (basePoint.x, basePoint.y + 5.0f, basePoint.x, basePoint.y + 10.0f, 1.0f);
    }
}

void PannerStage::drawSpeakers (juce::Graphics& g, const StageCamera& camera)
{
    const auto& table = getSpeakerTable();
    const auto activeLayout = audioProcessor.live.activeLayout.load (std::memory_order_relaxed);
    const auto speakerMode = ! layoutIsBinaural (activeLayout);
    const auto displayLayout = speakerMode ? activeLayout : (int) OutputLayout::SevenOneFour;
    const auto& layout = getLayoutInfo (displayLayout);

    unsigned bypassMask = 0;
    if (speakerMode)
        for (int channel = 0; channel < layout.numChannels; ++channel)
            if (rawParameter (audioProcessor,
                              paramIds::channelBypassIds[channel]) > 0.5f)
                bypassMask |= (1u << channel);

    for (int channel = 0; channel < layout.numChannels; ++channel)
    {
        const auto speakerType = layout.speakerTypes[(size_t) channel];
        if (speakerType < 0)
            continue;
        const auto& speaker = table[(size_t) speakerType];
        if (! speaker.spatial)
            continue;

        juce::Point<float> point;
        float depth = 0.0f;
        if (! projectWithCamera (camera, worldForSpeaker (speaker), point, depth))
            continue;

        const auto pixelsPerMetre = camera.focal / depth;
        const auto radius = juce::jlimit (4.8f, 9.5f, pixelsPerMetre * 0.078f);
        const auto bypassed = speakerMode && (bypassMask & (1u << channel)) != 0;
        const auto gain = speakerMode
            ? audioProcessor.live.speakerGains[(size_t) channel].load (std::memory_order_relaxed)
            : 0.0f;
        const auto energy = juce::jlimit (0.0f, 1.0f, gain * 1.6f);

        if (speakerMode && ! bypassed)
        {
            const auto glowRadius = radius * (2.4f + energy * 1.5f);
            g.setColour (colours::speakerBlue.withAlpha (0.05f + energy * 0.16f));
            g.fillEllipse (point.x - glowRadius, point.y - glowRadius,
                           glowRadius * 2.0f, glowRadius * 2.0f);
        }

        if (bypassed)
        {
            g.setColour (colours::panelBottom);
            g.fillEllipse (point.x - radius, point.y - radius,
                           radius * 2.0f, radius * 2.0f);
            g.setColour (colours::danger.withAlpha (0.60f));
            g.drawEllipse (point.x - radius, point.y - radius,
                           radius * 2.0f, radius * 2.0f, 1.1f);
            g.drawLine (point.x - radius * 0.72f, point.y + radius * 0.72f,
                        point.x + radius * 0.72f, point.y - radius * 0.72f, 1.1f);
        }
        else
        {
            juce::ColourGradient sphere (colours::speakerBlueLight.withAlpha (
                                             speakerMode ? 0.72f + 0.28f * energy : 0.40f),
                                         point.x - radius * 0.38f, point.y - radius * 0.45f,
                                         colours::speakerBlue.withAlpha (
                                             speakerMode ? 0.92f : 0.42f),
                                         point.x + radius * 0.48f, point.y + radius * 0.52f,
                                         false);
            g.setGradientFill (sphere);
            g.fillEllipse (point.x - radius, point.y - radius,
                           radius * 2.0f, radius * 2.0f);
            g.setColour (colours::speakerBlueLight.withAlpha (
                             speakerMode ? 0.35f + 0.45f * energy : 0.20f));
            g.drawEllipse (point.x - radius, point.y - radius,
                           radius * 2.0f, radius * 2.0f, 1.1f);
            g.setColour (juce::Colours::white.withAlpha (speakerMode ? 0.33f : 0.15f));
            g.fillEllipse (point.x - radius * 0.42f, point.y - radius * 0.52f,
                           radius * 0.50f, radius * 0.42f);
        }

        if (speakerMode)
        {
            g.setColour (bypassed ? colours::danger.withAlpha (0.70f)
                                  : (energy > 0.05f ? colours::text.withAlpha (0.92f)
                                                    : colours::muted.withAlpha (0.72f)));
            g.setFont (makeFont (8.0f, true, false, 0.02f));
            const auto labelWidth = 46.0f;
            auto labelX = point.x + radius + 3.0f;
            if (labelX + labelWidth > viewRect.getRight() - 2.0f)
                labelX = point.x - radius - 3.0f - labelWidth;
            g.drawText (speaker.shortName,
                        juce::Rectangle<float> (labelX, point.y - 7.0f, labelWidth, 14.0f),
                        juce::Justification::centredLeft, false);
        }
    }
}

void PannerStage::drawListener (juce::Graphics& g, const StageCamera& camera)
{
    juce::Point<float> headPoint, shoulderPoint, nosePoint;
    float headDepth = 0.0f, shoulderDepth = 0.0f, noseDepth = 0.0f;
    if (! projectWithCamera (camera, Vec3 { 0.0f, 0.0f, earHeight + 0.05f },
                             headPoint, headDepth)
        || ! projectWithCamera (camera, Vec3 { 0.0f, 0.0f, earHeight - 0.34f },
                                shoulderPoint, shoulderDepth))
        return;

    const auto headScale = camera.focal / headDepth;
    const auto shoulderScale = camera.focal / shoulderDepth;
    const auto headRx = juce::jlimit (9.0f, 26.0f, headScale * 0.170f);
    const auto headRy = juce::jlimit (11.0f, 32.0f, headScale * 0.205f);
    const auto shoulderRx = juce::jlimit (18.0f, 46.0f, shoulderScale * 0.46f);
    const auto shoulderRy = juce::jlimit (7.0f, 20.0f, shoulderScale * 0.165f);

    // Shoulders and neck.
    juce::ColourGradient shoulderGradient (
        juce::Colour (0xff796d5c), shoulderPoint.x, shoulderPoint.y - shoulderRy,
        juce::Colour (0xff29251f), shoulderPoint.x, shoulderPoint.y + shoulderRy, false);
    g.setGradientFill (shoulderGradient);
    g.fillEllipse (shoulderPoint.x - shoulderRx, shoulderPoint.y - shoulderRy,
                   shoulderRx * 2.0f, shoulderRy * 2.0f);
    g.setColour (juce::Colour (0xffbcb19f).withAlpha (0.40f));
    g.drawEllipse (shoulderPoint.x - shoulderRx, shoulderPoint.y - shoulderRy,
                   shoulderRx * 2.0f, shoulderRy * 2.0f, 1.0f);

    const auto neckWidth = headRx * 0.95f;
    const auto neckTop = headPoint.y + headRy * 0.55f;
    const auto neckBottom = shoulderPoint.y - shoulderRy * 0.20f;
    g.setColour (juce::Colour (0xff5f5340));
    g.fillRoundedRectangle (headPoint.x - neckWidth * 0.5f,
                            neckTop,
                            neckWidth,
                            juce::jmax (2.0f, neckBottom - neckTop), 5.0f);

    // Head with a soft directional highlight.
    juce::ColourGradient headGradient (
        juce::Colour (0xff9d907b).withAlpha (0.92f),
        headPoint.x - headRx * 0.35f, headPoint.y - headRy * 0.45f,
        juce::Colour (0xff38342b),
        headPoint.x + headRx * 0.50f, headPoint.y + headRy * 0.70f, false);
    g.setGradientFill (headGradient);
    g.fillEllipse (headPoint.x - headRx, headPoint.y - headRy,
                   headRx * 2.0f, headRy * 2.0f);
    g.setColour (juce::Colour (0xffc7b59c).withAlpha (0.50f));
    g.drawEllipse (headPoint.x - headRx, headPoint.y - headRy,
                   headRx * 2.0f, headRy * 2.0f, 1.0f);

    // Nose points toward world +Y (front), so the mannequin reads correctly
    // from every orbit angle.
    if (projectWithCamera (camera, Vec3 { 0.0f, 0.20f, earHeight + 0.015f },
                           nosePoint, noseDepth))
    {
        const auto direction = nosePoint - headPoint;
        const auto length = direction.getDistanceFrom ({ 0.0f, 0.0f });
        if (length > 1.0f)
        {
            const auto unit = direction / length;
            const auto perpendicular = juce::Point<float> (-unit.y, unit.x);
            juce::Path nose;
            nose.startNewSubPath (headPoint + unit * (headRx * 0.55f));
            nose.lineTo (headPoint + unit * (headRx * 1.08f) + perpendicular * (headRx * 0.22f));
            nose.lineTo (headPoint + unit * (headRx * 0.85f) - perpendicular * (headRx * 0.24f));
            nose.closeSubPath();
            g.setColour (juce::Colour (0xff958874));
            g.fillPath (nose);
            g.setColour (juce::Colour (0xffd7c5aa).withAlpha (0.40f));
            g.strokePath (nose, juce::PathStrokeType (0.8f));
        }
    }
}

void PannerStage::drawObject (juce::Graphics& g, const StageCamera& camera)
{
    const auto live = SpatialPosition {
        audioProcessor.live.azimuth.load (std::memory_order_relaxed),
        audioProcessor.live.elevation.load (std::memory_order_relaxed),
        audioProcessor.live.distance.load (std::memory_order_relaxed)
    };
    const auto objectWorld = worldForSpatial (live);
    juce::Point<float> point, originPoint, floorPoint;
    float depth = 0.0f, originDepth = 0.0f, floorDepth = 0.0f;
    if (! projectWithCamera (camera, objectWorld, point, depth))
        return;
    const auto pixelsPerMetre = camera.focal / depth;

    // Direction ray from the listening position to the object.
    if (projectWithCamera (camera, Vec3 { 0.0f, 0.0f, earHeight }, originPoint, originDepth))
    {
        const auto startWorld = addVec (Vec3 { 0.0f, 0.0f, earHeight },
                                        multiplyVec (subtractVec (objectWorld,
                                                                  Vec3 { 0.0f, 0.0f, earHeight }),
                                                     0.18f));
        juce::Point<float> startPoint;
        float startDepth = 0.0f;
        if (projectWithCamera (camera, startWorld, startPoint, startDepth))
        {
            const float dashes[] = { 3.0f, 4.5f };
            juce::Path rayLine;
            rayLine.startNewSubPath (startPoint);
            rayLine.lineTo (point);
            juce::Path dashed;
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, rayLine, dashes, 2);
            g.setColour (colours::amber.withAlpha (0.27f));
            g.fillPath (dashed);
        }
    }

    // Floor projection and vertical drop line give a depth cue.
    if (projectWithCamera (camera, Vec3 { objectWorld.x, objectWorld.y, 0.01f },
                           floorPoint, floorDepth))
    {
        g.setColour (colours::amber.withAlpha (0.13f));
        g.drawLine ({ point, floorPoint }, 1.0f);
        const auto shadowRx = juce::jlimit (5.0f, 22.0f, camera.focal / floorDepth * 0.13f);
        g.setColour (colours::amber.withAlpha (0.12f));
        g.fillEllipse (floorPoint.x - shadowRx, floorPoint.y - shadowRx * 0.36f,
                       shadowRx * 2.0f, shadowRx * 0.72f);
    }

    const auto coreRadius = juce::jlimit (8.0f, 14.0f, pixelsPerMetre * 0.11f);
    const auto ringRadius = coreRadius + 5.0f;

    // Soft amber halo.
    const auto glowRadius = coreRadius * 4.2f;
    juce::ColourGradient glow (colours::amber.withAlpha (0.25f), point.x, point.y,
                               colours::amber.withAlpha (0.0f),
                               point.x + glowRadius, point.y, true);
    g.setGradientFill (glow);
    g.fillEllipse (point.x - glowRadius, point.y - glowRadius,
                   glowRadius * 2.0f, glowRadius * 2.0f);

    g.setColour (colours::amber.withAlpha (0.22f));
    g.fillEllipse (point.x - ringRadius, point.y - ringRadius,
                   ringRadius * 2.0f, ringRadius * 2.0f);
    g.setColour (colours::amber.withAlpha (0.92f));
    g.drawEllipse (point.x - ringRadius, point.y - ringRadius,
                   ringRadius * 2.0f, ringRadius * 2.0f, 1.7f);

    juce::ColourGradient core (colours::amber.brighter (0.25f),
                               point.x - coreRadius * 0.45f, point.y - coreRadius * 0.55f,
                               colours::amberSoft,
                               point.x + coreRadius * 0.55f, point.y + coreRadius * 0.65f,
                               false);
    g.setGradientFill (core);
    g.fillEllipse (point.x - coreRadius, point.y - coreRadius,
                   coreRadius * 2.0f, coreRadius * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.75f));
    g.fillEllipse (point.x - coreRadius * 0.34f, point.y - coreRadius * 0.48f,
                   coreRadius * 0.48f, coreRadius * 0.48f);

    // Readable azimuth / elevation chip next to the object.
    const auto degree = juce::String::fromUTF8 ("\u00b0");
    const auto azimuth = juce::roundToInt (live.azimuthDeg);
    const auto elevation = juce::roundToInt (live.elevationDeg);
    const auto label = "AZ " + (azimuth >= 0 ? juce::String ("+") : juce::String())
                    + juce::String (azimuth) + degree + "   EL "
                    + (elevation >= 0 ? juce::String ("+") : juce::String())
                    + juce::String (elevation) + degree;
    const auto labelWidth = 140.0f;
    const auto labelHeight = 20.0f;
    auto labelX = point.x + ringRadius + 10.0f;
    if (labelX + labelWidth > viewRect.getRight() - 4.0f)
        labelX = point.x - ringRadius - 10.0f - labelWidth;
    labelX = juce::jlimit (viewRect.getX() + 4.0f,
                           juce::jmax (viewRect.getX() + 4.0f,
                                       viewRect.getRight() - 4.0f - labelWidth),
                           labelX);
    auto labelY = point.y - ringRadius - labelHeight - 7.0f;
    if (labelY < viewRect.getY() + 4.0f)
        labelY = point.y + ringRadius + 9.0f;
    drawPill (g, { labelX, labelY, labelWidth, labelHeight }, label,
              colours::panelRaised.withAlpha (0.91f), colours::amber, 8.2f);
}
} // namespace atmos::ui
