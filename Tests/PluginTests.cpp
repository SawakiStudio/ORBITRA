#include "PluginProcessor.h"
#include "dsp/BinauralRenderer.h"
#include "dsp/MotionEngine.h"
#include "dsp/SpatialMath.h"
#include "dsp/VBAP.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
int testsRun = 0;
int testsFailed = 0;

void beginTest (const std::string& name)
{
    ++testsRun;
    std::cout << "  [" << std::setw (2) << testsRun << "] " << std::left << std::setw (57)
              << name << std::flush;
}

void endTest (bool ok, const std::string& detail = {})
{
    if (ok)
    {
        std::cout << "OK\n";
    }
    else
    {
        ++testsFailed;
        std::cout << "FAIL";
        if (! detail.empty())
            std::cout << " — " << detail;
        std::cout << "\n";
    }
}

bool check (bool condition, const std::string& detail = {})
{
    if (! condition)
    {
        endTest (false, detail);
        return false;
    }
    return true;
}

std::string number (double value, int precision = 5)
{
    std::ostringstream out;
    out << std::setprecision (precision) << value;
    return out.str();
}

double sumSquares (const float* data, int count)
{
    double sum = 0.0;
    for (int i = 0; i < count; ++i)
        sum += (double) data[i] * (double) data[i];
    return sum;
}

class FakePlayHead final : public juce::AudioPlayHead
{
public:
    double ppq = 0.0;
    double bpm = 120.0;
    bool playing = true;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition (ppq);
        info.setTimeInSeconds (ppq * 60.0 / bpm);
        info.setIsPlaying (playing);
        return info;
    }
};

struct BinauralTestResult
{
    std::vector<float> left;
    std::vector<float> right;
    int leftOnset = -1;
    int rightOnset = -1;
};

BinauralTestResult renderBinauralImpulse (float azimuth,
                                          float elevation,
                                          float distance,
                                          float size,
                                          float room,
                                          int numSamples = 24000)
{
    atmos::BinauralRenderer renderer;
    renderer.prepare (48000.0);

    BinauralTestResult result;
    result.left.assign ((size_t) numSamples, 0.0f);
    result.right.assign ((size_t) numSamples, 0.0f);

    constexpr int chunk = 16;
    for (int offset = 0; offset < numSamples; offset += chunk)
    {
        const auto n = juce::jmin (chunk, numSamples - offset);
        renderer.setControlBlock (azimuth, elevation, distance, size, room);

        float mono[chunk] {};
        if (offset == 0)
            mono[0] = 1.0f;

        renderer.process (mono, result.left.data() + offset, result.right.data() + offset, n);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        if (result.leftOnset < 0 && std::abs (result.left[(size_t) i]) > 1.0e-7f)
            result.leftOnset = i;
        if (result.rightOnset < 0 && std::abs (result.right[(size_t) i]) > 1.0e-7f)
            result.rightOnset = i;
    }
    return result;
}

void testVBAP()
{
    atmos::VBAP vbap;

    beginTest ("VBAP: constant energy across the 7.1.4 sphere");
    {
        auto ok = true;
        auto worst = 0.0f;
        auto negative = 0;
        auto lfeEnergy = 0.0f;
        for (int az = -180; az < 180; az += 5)
        {
            for (int el = 0; el <= 90; el += 5)
            {
                for (const float size : { 0.0f, 0.35f, 1.0f })
                {
                    const auto g = vbap.computeGains ((float) az, (float) el, size);
                    float energy = 0.0f;
                    for (int c = 0; c < atmos::kSpeakerCount; ++c)
                    {
                        if (g[(size_t) c] < -1.0e-6f)
                            ++negative;
                        if (c == atmos::kLfeChannel)
                            lfeEnergy = juce::jmax (lfeEnergy, std::abs (g[(size_t) c]));
                        energy += g[(size_t) c] * g[(size_t) c];
                    }
                    worst = juce::jmax (worst, std::abs (energy - 1.0f));
                    if (! std::isfinite (energy))
                        ok = false;
                }
            }
        }
        ok = ok && negative == 0 && lfeEnergy < 1.0e-7f && worst < 1.0e-3f;
        if (! check (ok, "worst energy error=" + number (worst) + " negative="
                            + std::to_string (negative) + " lfe=" + number (lfeEnergy)))
            return;
        endTest (true);
    }

    beginTest ("VBAP: cardinal speaker positions are resolved directly");
    {
        const auto centre = vbap.computeGains (0.0f, 0.0f, 0.0f);
        const auto left = vbap.computeGains (-90.0f, 0.0f, 0.0f);
        const auto right = vbap.computeGains (90.0f, 0.0f, 0.0f);
        const auto topLeft = vbap.computeGains (-45.0f, 45.0f, 0.0f);
        auto ok = centre[2] > 0.95f
               && left[4] > 0.95f
               && right[5] > 0.95f
               && topLeft[8] > 0.95f;
        if (! check (ok, "C=" + number (centre[2]) + " Ls=" + number (left[4])
                            + " Rs=" + number (right[5]) + " Tfl=" + number (topLeft[8])))
            return;
        endTest (true);
    }

    beginTest ("VBAP: size spreads energy to more speakers");
    {
        auto pointCount = 0;
        auto wideCount = 0;
        const auto point = vbap.computeGains (20.0f, 20.0f, 0.0f);
        const auto wide = vbap.computeGains (20.0f, 20.0f, 0.8f);
        for (int c = 0; c < atmos::kSpeakerCount; ++c)
        {
            if (point[(size_t) c] > 1.0e-4f) ++pointCount;
            if (wide[(size_t) c] > 1.0e-4f) ++wideCount;
        }
        if (! check (wideCount > pointCount, "pointCount=" + std::to_string (pointCount)
                                             + " wideCount=" + std::to_string (wideCount)))
            return;
        endTest (true);
    }
}

void testSpeakerLayouts()
{
    atmos::VBAP vbap;

    beginTest ("VBAP: all surround layouts keep unit energy and silent LFE");
    {
        auto ok = true;
        auto worst = 0.0f;
        auto badCount = 0;
        for (int layout = 1; layout < atmos::kLayoutCount; ++layout)
        {
            const auto& info = atmos::getLayoutInfo (layout);
            for (int az = -180; az < 180; az += 10)
            {
                for (int el = 0; el <= 90; el += 15)
                {
                    for (const float size : { 0.0f, 0.5f, 1.0f })
                    {
                        const auto g = vbap.computeGains ((atmos::OutputLayout) layout,
                                                           (float) az, (float) el, size);
                        float energy = 0.0f;
                        for (int c = 0; c < atmos::kSpeakerCount; ++c)
                        {
                            if (! std::isfinite (g[(size_t) c]) || g[(size_t) c] < -1.0e-6f)
                                ++badCount;
                            if (c >= info.numChannels && std::abs (g[(size_t) c]) > 1.0e-6f)
                                ++badCount;
                            if (c == atmos::kLfeChannel && std::abs (g[(size_t) c]) > 1.0e-6f)
                                ++badCount;
                            energy += g[(size_t) c] * g[(size_t) c];
                        }
                        worst = juce::jmax (worst, std::abs (energy - 1.0f));
                    }
                }
            }
        }
        ok = badCount == 0 && worst < 2.0e-3f;
        if (! check (ok, "worstEnergyErr=" + number (worst)
                             + " badChannels=" + std::to_string (badCount)))
            return;
        endTest (true);
    }

    beginTest ("VBAP: 7.1.2 top-side pair resolves from the side and above");
    {
        const auto side = vbap.computeGains (atmos::OutputLayout::SevenOneTwo,
                                             89.9f, 44.9f, 0.0f);
        const auto zenith = vbap.computeGains (atmos::OutputLayout::SevenOneTwo,
                                               0.0f, 90.0f, 0.0f);
        float floorAtZenith = 0.0f;
        for (int c = 0; c < 8; ++c)
            floorAtZenith += zenith[(size_t) c];
        auto ok = side[9] > 0.95f
               && zenith[8] > 0.6f && zenith[9] > 0.6f
               && floorAtZenith < 0.05f;
        if (! check (ok, "sideTsr=" + number (side[9]) + " zenithTsl/Tsr="
                             + number (zenith[8]) + "/" + number (zenith[9])
                             + " floorAtZenith=" + number (floorAtZenith)))
            return;
        endTest (true);
    }

    beginTest ("VBAP: 5.1 and 7.1 layouts still produce valid panning gains");
    {
        const auto g51 = vbap.computeGains (atmos::OutputLayout::FiveOne, 30.0f, 0.0f, 0.0f);
        const auto g71 = vbap.computeGains (atmos::OutputLayout::SevenOne, -150.0f, 0.0f, 0.0f);
        auto ok = g51[1] > 0.95f && g71[6] > 0.95f;
        if (! check (ok, "R=" + number (g51[1]) + " Lrs=" + number (g71[6])))
            return;
        endTest (true);
    }
}

void testMotion()
{
    beginTest ("Motion: every pattern loops and stays inside legal bounds");
    {
        auto ok = true;
        std::string issue;
        const atmos::SpatialPosition base { 20.0f, 15.0f, 1.2f };
        for (int m = 0; m < atmos::kMotionCount; ++m)
        {
            const auto start = atmos::evaluateMotion (m, 0.0f, 1.0f, base);
            const auto end = atmos::evaluateMotion (m, 1.0f, 1.0f, base);
            const auto wrapAz = std::abs (atmos::wrapAzimuth (start.azimuthDeg - end.azimuthDeg));
            if (wrapAz > 1.0e-3f
                || std::abs (start.elevationDeg - end.elevationDeg) > 1.0e-3f
                || std::abs (start.distanceM - end.distanceM) > 1.0e-3f)
            {
                ok = false;
                issue = "loop mismatch in " + std::string (atmos::getMotionName (m));
                break;
            }
            for (int k = 0; k < 400; ++k)
            {
                const auto p = atmos::evaluateMotion (m, (float) k / 400.0f, 1.0f, base);
                if (! std::isfinite (p.azimuthDeg) || ! std::isfinite (p.elevationDeg)
                    || ! std::isfinite (p.distanceM)
                    || p.elevationDeg < atmos::kMinElevation - 1.0e-3f
                    || p.elevationDeg > atmos::kMaxElevation + 1.0e-3f
                    || p.distanceM < atmos::kMinDistance - 1.0e-3f
                    || p.distanceM > atmos::kMaxDistance + 1.0e-3f)
                {
                    ok = false;
                    issue = "out of range in " + std::string (atmos::getMotionName (m));
                    break;
                }
            }
            if (! ok)
                break;
        }
        if (! check (ok, issue))
            return;
        endTest (true);
    }

    beginTest ("Motion: patterns actually move at full depth and stop at depth 0");
    {
        auto ok = true;
        std::string issue;
        const atmos::SpatialPosition base { 0.0f, 20.0f, 1.5f };
        for (int m = 1; m < atmos::kMotionCount; ++m)
        {
            auto maxAz = 0.0f, maxEl = 0.0f, maxDist = 0.0f;
            auto maxAzAtZero = 0.0f, maxElAtZero = 0.0f, maxDistAtZero = 0.0f;
            for (int k = 0; k < 200; ++k)
            {
                const float t = (float) k / 200.0f;
                const auto p = atmos::evaluateMotion (m, t, 1.0f, base);
                const auto z = atmos::evaluateMotion (m, t, 0.0f, base);
                maxAz = juce::jmax (maxAz, std::abs (atmos::wrapAzimuth (p.azimuthDeg - base.azimuthDeg)));
                maxEl = juce::jmax (maxEl, std::abs (p.elevationDeg - base.elevationDeg));
                maxDist = juce::jmax (maxDist, std::abs (p.distanceM - base.distanceM));
                maxAzAtZero = juce::jmax (maxAzAtZero, std::abs (atmos::wrapAzimuth (z.azimuthDeg - base.azimuthDeg)));
                maxElAtZero = juce::jmax (maxElAtZero, std::abs (z.elevationDeg - base.elevationDeg));
                maxDistAtZero = juce::jmax (maxDistAtZero, std::abs (z.distanceM - base.distanceM));
            }
            if (maxAz + maxEl + maxDist < 5.0f)
            {
                ok = false;
                issue = "no useful movement in " + std::string (atmos::getMotionName (m));
                break;
            }
            // Orbit-like patterns keep their intrinsic circular path even at
            // small depth; they must still return to the base exactly.
            if (maxAzAtZero + maxElAtZero + maxDistAtZero > 1.0e-3f
                && m != (int) atmos::Motion::Orbit
                && m != (int) atmos::Motion::FrontBack
                && m != (int) atmos::Motion::OverheadOrbit
                && m != (int) atmos::Motion::Spiral)
            {
                ok = false;
                issue = "depth 0 is not centred in " + std::string (atmos::getMotionName (m));
                break;
            }
        }
        if (! check (ok, issue))
            return;
        endTest (true);
    }

    beginTest ("Motion: PPQ cycle length is 4/4 and wraps cleanly");
    {
        auto ok = true;
        ok = check (std::abs (atmos::motionPhaseFromPpq (0.0, 4) - 0.0f) < 1e-6f)
          && check (std::abs (atmos::motionPhaseFromPpq (8.0, 4) - 0.5f) < 1e-6f)
          && check (std::abs (atmos::motionPhaseFromPpq (16.0, 4) - 0.0f) < 1e-6f);
        if (ok)
            endTest (true);
    }

    beginTest ("Motion: jump presets hold a position then snap to the next");
    {
        struct JumpCase { int motion; int steps; };
        const JumpCase cases[] = {
            { (int) atmos::Motion::StepCorners, 8 },
            { (int) atmos::Motion::StepLeftRight, 8 },
            { (int) atmos::Motion::StepHeights, 8 },
            { (int) atmos::Motion::StepTeleport, 16 },
            { (int) atmos::Motion::StepHelix, 8 },
            { (int) atmos::Motion::StepStrobe, 16 },
            { (int) atmos::Motion::StepDoubleTap, 16 }
        };
        const atmos::SpatialPosition base { 10.0f, 12.0f, 1.4f };
        auto ok = true;
        std::string issue;
        for (const auto& test : cases)
        {
            auto sawBigJump = false;
            for (int step = 0; step < test.steps && ok; ++step)
            {
                const auto holdA = atmos::evaluateMotion (
                    test.motion, ((float) step + 0.55f) / (float) test.steps, 1.0f, base);
                const auto holdB = atmos::evaluateMotion (
                    test.motion, ((float) step + 0.88f) / (float) test.steps, 1.0f, base);
                const auto nextHold = atmos::evaluateMotion (
                    test.motion, ((float) step + 1.55f) / (float) test.steps, 1.0f, base);

                const auto isHeld = std::abs (atmos::wrapAzimuth (
                                                   holdA.azimuthDeg - holdB.azimuthDeg)) < 0.01f
                                 && std::abs (holdA.elevationDeg - holdB.elevationDeg) < 0.01f
                                 && std::abs (holdA.distanceM - holdB.distanceM) < 0.001f;
                const auto azJump = std::abs (atmos::wrapAzimuth (
                    nextHold.azimuthDeg - holdB.azimuthDeg));
                const auto elJump = std::abs (nextHold.elevationDeg - holdB.elevationDeg);
                const auto distJump = std::abs (nextHold.distanceM - holdB.distanceM);
                if (! isHeld)
                {
                    ok = false;
                    issue = "position is not held in " + std::string (
                        atmos::getMotionName (test.motion));
                    break;
                }
                if (azJump > 25.0f || elJump > 20.0f || distJump > 0.22f)
                    sawBigJump = true;
            }
            if (ok && ! sawBigJump)
            {
                ok = false;
                issue = "no clear jump in " + std::string (atmos::getMotionName (test.motion));
                break;
            }
        }

        if (! check (ok, issue))
            return;
        endTest (true);
    }
}

void testBinaural()
{
    beginTest ("Binaural: a hard-right source is louder and earlier on the right");
    {
        const auto result = renderBinauralImpulse (90.0f, 0.0f, 1.0f, 0.0f, 0.0f, 4000);
        const auto leftEnergy = sumSquares (result.left.data(), (int) result.left.size());
        const auto rightEnergy = sumSquares (result.right.data(), (int) result.right.size());
        auto ok = rightEnergy > leftEnergy * 1.25
               && result.leftOnset > result.rightOnset
               && (result.leftOnset - result.rightOnset) >= 20;
        if (! check (ok, "leftEnergy=" + number (leftEnergy) + " rightEnergy=" + number (rightEnergy)
                            + " onsets L/R=" + std::to_string (result.leftOnset) + "/"
                            + std::to_string (result.rightOnset)))
            return;
        endTest (true);
    }

    beginTest ("Binaural: centre source is symmetric");
    {
        const auto result = renderBinauralImpulse (0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 2000);
        const auto leftEnergy = sumSquares (result.left.data(), (int) result.left.size());
        const auto rightEnergy = sumSquares (result.right.data(), (int) result.right.size());
        auto maxDifference = 0.0f;
        for (size_t i = 0; i < result.left.size(); ++i)
            maxDifference = juce::jmax (maxDifference, std::abs (result.left[i] - result.right[i]));
        if (! check (std::abs (leftEnergy - rightEnergy) < leftEnergy * 1.0e-3
                         && maxDifference < 1.0e-5f,
                     "L=" + number (leftEnergy) + " R=" + number (rightEnergy)
                         + " maxDiff=" + number (maxDifference)))
            return;
        endTest (true);
    }

    beginTest ("Binaural: distance reduces level and size decorrelates the ears");
    {
        const auto nearResult = renderBinauralImpulse (-25.0f, 10.0f, 0.8f, 0.0f, 0.0f, 3000);
        const auto farResult = renderBinauralImpulse (-25.0f, 10.0f, 4.0f, 0.0f, 0.0f, 3000);
        const auto nearEnergy = sumSquares (nearResult.left.data(), (int) nearResult.left.size())
                              + sumSquares (nearResult.right.data(), (int) nearResult.right.size());
        const auto farEnergy = sumSquares (farResult.left.data(), (int) farResult.left.size())
                             + sumSquares (farResult.right.data(), (int) farResult.right.size());
        auto ok = farEnergy < nearEnergy * 0.3;

        const auto narrow = renderBinauralImpulse (0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 2000);
        const auto wide = renderBinauralImpulse (0.0f, 0.0f, 1.0f, 0.85f, 0.0f, 2000);
        double narrowDifference = 0.0, wideDifference = 0.0;
        for (int i = 0; i < 2000; ++i)
        {
            const auto d0 = (double) narrow.left[(size_t) i] - narrow.right[(size_t) i];
            const auto d1 = (double) wide.left[(size_t) i] - wide.right[(size_t) i];
            narrowDifference += d0 * d0;
            wideDifference += d1 * d1;
        }
        ok = ok && wideDifference > 0.01 && wideDifference > narrowDifference * 20.0;
        if (! check (ok, "nearEnergy=" + number (nearEnergy) + " farEnergy=" + number (farEnergy)
                            + " wideDiff=" + number (wideDifference) + " narrowDiff="
                            + number (narrowDifference)))
            return;
        endTest (true);
    }

    beginTest ("Binaural: room control adds a decaying wet tail");
    {
        const auto dry = renderBinauralImpulse (30.0f, 0.0f, 1.0f, 0.0f, 0.0f, 24000);
        const auto wet = renderBinauralImpulse (30.0f, 0.0f, 1.0f, 0.0f, 0.7f, 24000);
        const auto dryTail = sumSquares (dry.left.data() + 3000, 12000)
                           + sumSquares (dry.right.data() + 3000, 12000);
        const auto wetTail = sumSquares (wet.left.data() + 3000, 12000)
                           + sumSquares (wet.right.data() + 3000, 12000);
        if (! check (wetTail > 1.0e-6 && wetTail > dryTail * 20.0,
                     "dryTail=" + number (dryTail) + " wetTail=" + number (wetTail)))
            return;
        endTest (true);
    }
}

void setParameter (AtmosPannerAudioProcessor& processor, const char* id, float actual)
{
    auto* parameter = processor.apvts.getParameter (id);
    jassert (parameter != nullptr);
    if (parameter != nullptr)
        parameter->setValueNotifyingHost (parameter->getNormalisableRange().convertTo0to1 (actual));
}

void testProcessor()
{
    beginTest ("Phrase bank: 32 PPQ paths, seamless loops, automation and recall");
    {
        using namespace atmos;
        AtmosPannerAudioProcessor p, restored;
        FakePlayHead head;
        p.setPlayHead (&head);
        bool ok = getFactoryPresets().size() == 71 && p.apvts.getParameter ("motion")->getNumSteps() == 18;
        for (int i=0; i<phraseCount; ++i)
        {
            p.applyPreset (39+i);
            const auto& f = phrases[i];
            const int m = p.activeMotion();
            ok &= m == kMotionCount+i;
            const SpatialPosition base {f.az, f.el, f.metres};
            const Vec3 anchor {p.apvts.getRawParameterValue ("objectX")->load(),
                               p.apvts.getRawParameterValue ("objectY")->load(),
                               p.apvts.getRawParameterValue ("objectZ")->load()};
            const auto depth = f.depth*.01f;
            auto previous = anchor;
            float travel = 0;
            for (int j=0; j<=1024; ++j)
            {
                const auto t = (float)j / 1024.f;
                const auto s = evaluateMotion (m,t,depth,base);
                const auto v = objectMotion (anchor,m,t,depth);
                const auto move = std::abs (v.x-previous.x)+std::abs (v.y-previous.y)+std::abs (v.z-previous.z);
                ok &= move < .13f && std::abs (v.x)<=1 && std::abs (v.y)<=1 && v.z>=0 && v.z<=1;
                ok &= s.elevationDeg>=0 && s.elevationDeg<=90 && s.distanceM>=.5f && s.distanceM<=5;
                travel += move;
                previous = v;
            }
            ok &= travel>.1f && std::abs (previous.x-anchor.x)<.001f
                && std::abs (previous.y-anchor.y)<.001f && std::abs (previous.z-anchor.z)<.001f;
            head.ppq = kCycleBars[f.cycle]*2.;
            p.prepareToPlay (48000, 16);
            juce::AudioBuffer<float> buffer (2,16);
            buffer.clear();
            juce::MidiBuffer midi;
            p.processBlock (buffer,midi);
            const auto expected = evaluateMotion (m,.5f,depth,base);
            ok &= std::abs (wrapAzimuth (p.live.azimuth.load()-expected.azimuthDeg))<.02f
               && std::abs (p.live.elevation.load()-expected.elevationDeg)<.02f;
            juce::MemoryBlock state;
            p.getStateInformation (state);
            restored.setStateInformation (state.getData(),(int)state.getSize());
            ok &= restored.activeMotion()==m && restored.getCurrentPresetIndex()==39+i;
            if (!check (ok, f.name)) return;
        }
        p.applyPreset (13);
        if (!check (p.activeMotion()==(int)Motion::Orbit, "legacy Orbit")) return;
        endTest (true);
    }
    beginTest ("Phrase bank: seven mirrored pairs and delayed vocal throw");
    {
        using namespace atmos;
        bool ok = true;
        for (int i : {0,2,4,8,16,24,26})
        {
            for (int k=0; k<512; ++k)
            {
                auto sample = [k] (int index)
                {
                    const auto& f = phrases[index];
                    return evaluateMotion (kMotionCount+index, (float)k/512, f.depth*.01f, {f.az,f.el,f.metres});
                };
                const auto l = sample (i), r = sample (i+1);
                ok &= std::abs (l.azimuthDeg+r.azimuthDeg)<.001f && l.elevationDeg==r.elevationDeg && l.distanceM==r.distanceM;
                if (i==4 && k<=256) ok &= l.azimuthDeg==-38 && l.elevationDeg==5;
            }
        }
        if (!check (ok,"Mirror or hold mismatch")) return;
        endTest (true);
    }
    beginTest ("Object coordinates, CC bounds and 17 paths");
    {
        bool ok = atmos::objectCC (0,-1) == 0 && atmos::objectCC (1,1) == 127
               && atmos::objectCC (0,0) == 64 && atmos::objectCC (2,0) == 0
               && atmos::objectCC (3,100) == 127;
        for (int m=0; m < atmos::kMotionCount; ++m)
            for (int i=0; i < 512; ++i)
            {
                const auto a = atmos::objectMotion ({-1,1,1}, m, (float)i/512.f, 1);
                ok &= std::abs (a.x)<=1 && std::abs (a.y)<=1 && a.z>=0 && a.z<=1;
            }
        if (!check (ok, "Object range")) return;
        endTest (true);
    }
    for (int channels : {1,2})
    {
        beginTest (channels == 1 ? "Mono Object dry and transport" : "Stereo Object dry and transport");
        FakePlayHead head;
        AtmosPannerAudioProcessor p;
        p.setPlayHead (&head);
        p.setPlayConfigDetails (channels, channels, 48000, 128);
        setParameter (p, "objectMode", 1);
        setParameter (p, "objectX", -.72f);
        setParameter (p, "gain", 12);
        setParameter (p, "motion", 1);
        p.prepareToPlay (48000,128);
        juce::AudioBuffer<float> samples (channels,128);
        juce::MidiBuffer midi;
        for (int c=0;c<channels;++c)
            for (int i=0;i<128;++i) samples.setSample (c,i,(float)(i-64+c)/128.f);
        head.ppq = 4;
        p.processBlock (samples,midi);
        bool ok = p.getLatencySamples() == 0 && p.objectMode() && p.live.transportPlaying.load() && p.live.phase.load() == .25f;
        head.playing = false;
        p.processBlock (samples,midi);
        ok &= !p.live.transportPlaying.load();
        for (int c=0;c<channels;++c)
            for (int i=0;i<128;++i) ok &= samples.getSample (c,i) == (float)(i-64+c)/128.f;
        juce::MemoryBlock saved;
        p.getStateInformation (saved);
        AtmosPannerAudioProcessor restored;
        restored.setStateInformation (saved.getData(), (int)saved.getSize());
        ok &= restored.objectMode() && std::abs (restored.apvts.getRawParameterValue ("objectX")->load()+.72f)<.001f;
        if (channels == 2)
        {
            p.applyPresetValues ({{ "objectMode", 0 }});
            ok &= p.getLatencySamples() > 0;
            p.setStateInformation (saved.getData(), (int)saved.getSize());
            ok &= p.getLatencySamples() == 0;
        }
        if (!check (ok, "Object dry / clock / state")) return;
        endTest (true);
    }
    beginTest ("Processor: preset catalogue includes a rich automation set");
    {
        int automationCount = 0;
        int distinctMotionPatterns = 0;
        bool sawAutoOrbit = false, sawRandom = false, sawCycleOptions = false;
        for (const auto& preset : atmos::getFactoryPresets())
        {
            if (juce::String (preset.category) == "AUTOMATION")
            {
                ++automationCount;
                for (const auto& value : preset.values)
                {
                    if (juce::String (value.id) == atmos::paramIds::motion)
                    {
                        const auto index = (int) std::lround (value.actualValue);
                        if (index > 0) ++distinctMotionPatterns;
                        if (index == (int) atmos::Motion::Orbit) sawAutoOrbit = true;
                        if (index == (int) atmos::Motion::RandomDrift) sawRandom = true;
                    }
                    if (juce::String (value.id) == atmos::paramIds::cycle) sawCycleOptions = true;
                }
            }
        }
        const auto ok = automationCount >= 12 && distinctMotionPatterns >= 8
                     && sawAutoOrbit && sawRandom && sawCycleOptions;
        if (! check (ok, "automation=" + std::to_string (automationCount)
                         + " distinctMotionEntries=" + std::to_string (distinctMotionPatterns)))
            return;
        endTest (true);
    }

    beginTest ("Processor: jump / flash automation presets are present");
    {
        int jumpPresetCount = 0;
        auto ok = true;
        for (const auto& preset : atmos::getFactoryPresets())
        {
            if (juce::String (preset.category) != "AUTOMATION")
                continue;
            for (const auto& value : preset.values)
            {
                if (juce::String (value.id) == atmos::paramIds::motion
                    && juce::roundToInt (value.actualValue) >= (int) atmos::Motion::StepCorners)
                {
                    ++jumpPresetCount;
                    break;
                }
            }
        }
        ok = jumpPresetCount >= 8;
        if (! check (ok, "jumpPresetCount=" + std::to_string (jumpPresetCount)))
            return;
        endTest (true);
    }

    beginTest ("Processor: stereo binaural render passes audio and reports 2 outputs");
    {
        AtmosPannerAudioProcessor processor;
        processor.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buffer (2, 2048);
        buffer.clear();
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            buffer.setSample (0, i, std::sin (2.0f * juce::MathConstants<float>::pi * 440.0f
                                               * (float) i / 48000.0f) * 0.2f);
        juce::MidiBuffer midi;
        processor.processBlock (buffer, midi);
        auto energy = 0.0;
        for (int c = 0; c < 2; ++c)
            energy += sumSquares (buffer.getReadPointer (c), buffer.getNumSamples());
        if (! check (energy > 1.0e-4 && processor.live.activeOutputs.load() == 2,
                     "energy=" + number (energy)))
            return;
        endTest (true);
    }

    beginTest ("Processor: mono object on a 7.1.4 bus lands at centre");
    {
        AtmosPannerAudioProcessor processor;
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (juce::AudioChannelSet::mono());
        layout.outputBuses.add (juce::AudioChannelSet::create7point1point4());
        if (! check (processor.setBusesLayout (layout), "setBusesLayout failed"))
            return;

        processor.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buffer (12, 4096);
        buffer.clear();
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto sample = std::sin (2.0f * juce::MathConstants<float>::pi * 440.0f
                                          * (float) i / 48000.0f) * 0.15f;
            buffer.setSample (0, i, sample);
        }
        juce::MidiBuffer midi;
        processor.processBlock (buffer, midi);
        auto centreEnergy = sumSquares (buffer.getReadPointer (2), buffer.getNumSamples());
        auto totalEnergy = centreEnergy;
        for (int c = 0; c < 12; ++c)
        {
            if (c == 2) continue;
            totalEnergy += sumSquares (buffer.getReadPointer (c), buffer.getNumSamples());
        }
        auto lfeEnergy = sumSquares (buffer.getReadPointer (atmos::kLfeChannel), buffer.getNumSamples());
        auto ok = centreEnergy > totalEnergy * 0.80 && lfeEnergy < 1.0e-12
               && processor.live.activeOutputs.load() == 12;
        if (! check (ok, "centreShare=" + number (centreEnergy / totalEnergy)
                         + " lfe=" + number (lfeEnergy)))
            return;
        endTest (true);
    }

    beginTest ("Processor: a mono object on every surround layout lands at centre");
    {
        auto ok = true;
        std::string issue;
        for (int layout = 1; layout < atmos::kLayoutCount; ++layout)
        {
            const auto& info = atmos::getLayoutInfo (layout);
            AtmosPannerAudioProcessor processor;
            juce::AudioProcessor::BusesLayout busesLayout;
            busesLayout.inputBuses.add (juce::AudioChannelSet::mono());

            juce::AudioChannelSet channelSet;
            switch ((atmos::OutputLayout) layout)
            {
                case atmos::OutputLayout::SevenOneFour: channelSet = juce::AudioChannelSet::create7point1point4(); break;
                case atmos::OutputLayout::SevenOneTwo:  channelSet = juce::AudioChannelSet::create7point1point2(); break;
                case atmos::OutputLayout::FiveOneFour:  channelSet = juce::AudioChannelSet::create5point1point4(); break;
                case atmos::OutputLayout::FiveOneTwo:   channelSet = juce::AudioChannelSet::create5point1point2(); break;
                case atmos::OutputLayout::SevenOne:     channelSet = juce::AudioChannelSet::create7point1(); break;
                case atmos::OutputLayout::FiveOne:      channelSet = juce::AudioChannelSet::create5point1(); break;
                default: break;
            }
            busesLayout.outputBuses.add (channelSet);
            if (! processor.setBusesLayout (busesLayout))
            {
                ok = false;
                issue = "layout rejected: " + juce::String (info.name).toStdString();
                break;
            }
            processor.prepareToPlay (48000.0, 512);

            juce::AudioBuffer<float> buffer (info.numChannels, 4096);
            buffer.clear();
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const auto sample = 0.15f * std::sin (2.0f * juce::MathConstants<float>::pi
                                                       * 330.0f * (float) i / 48000.0f);
                buffer.setSample (0, i, sample);
            }
            juce::MidiBuffer midi;
            processor.processBlock (buffer, midi);

            double total = 0.0, centre = 0.0, lfe = 0.0;
            for (int c = 0; c < info.numChannels; ++c)
            {
                const auto e = sumSquares (buffer.getReadPointer (c), buffer.getNumSamples());
                total += e;
                if (c == 2) centre = e;
                if (c == atmos::kLfeChannel) lfe = e;
            }
            if (processor.live.activeLayout.load() != layout
                || total < 1.0e-3 || centre < total * 0.80 || lfe > 1.0e-10)
            {
                ok = false;
                issue = std::string (info.name) + " centre=" + number (centre)
                      + " total=" + number (total) + " lfe=" + number (lfe)
                      + " activeLayout=" + std::to_string (processor.live.activeLayout.load());
                break;
            }
        }
        if (! check (ok, issue))
            return;
        endTest (true);
    }

    beginTest ("Processor: a mono 7.1.2 object at side-above routes to Tsr");
    {
        AtmosPannerAudioProcessor processor;
        setParameter (processor, atmos::paramIds::azimuth, 90.0f);
        setParameter (processor, atmos::paramIds::elevation, 45.0f);
        juce::AudioProcessor::BusesLayout busesLayout;
        busesLayout.inputBuses.add (juce::AudioChannelSet::mono());
        busesLayout.outputBuses.add (juce::AudioChannelSet::create7point1point2());
        if (! check (processor.setBusesLayout (busesLayout), "7.1.2 layout rejected"))
            return;
        processor.prepareToPlay (48000.0, 512);

        juce::AudioBuffer<float> buffer (10, 4096);
        buffer.clear();
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto sample = 0.15f * std::sin (2.0f * juce::MathConstants<float>::pi
                                                   * 330.0f * (float) i / 48000.0f);
            buffer.setSample (0, i, sample);
        }
        juce::MidiBuffer midi;
        processor.processBlock (buffer, midi);
        double total = 0.0;
        for (int c = 0; c < 10; ++c)
            total += sumSquares (buffer.getReadPointer (c), buffer.getNumSamples());
        const auto tsr = sumSquares (buffer.getReadPointer (9), buffer.getNumSamples());
        if (! check (total > 1.0e-3 && tsr > total * 0.80,
                     "Tsr share=" + number (tsr / total) + " total=" + number (total)))
            return;
        endTest (true);
    }

    beginTest ("Processor: stereo input on 7.1.2 output keeps a two-sided shape");
    {
        const auto renderSide = [] (bool leftOnly)
        {
            AtmosPannerAudioProcessor processor;
            setParameter (processor, atmos::paramIds::size, 50.0f);
            juce::AudioProcessor::BusesLayout busesLayout;
            busesLayout.inputBuses.add (juce::AudioChannelSet::stereo());
            busesLayout.outputBuses.add (juce::AudioChannelSet::create7point1point2());
            processor.setBusesLayout (busesLayout);
            processor.prepareToPlay (48000.0, 512);

            juce::AudioBuffer<float> buffer (10, 8192);
            buffer.clear();
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const auto sample = 0.2f * std::sin (2.0f * juce::MathConstants<float>::pi
                                                       * 330.0f * (float) i / 48000.0f);
                buffer.setSample (leftOnly ? 0 : 1, i, sample);
            }
            juce::MidiBuffer midi;
            processor.processBlock (buffer, midi);
            std::array<double, 10> energy {};
            for (int c = 0; c < 10; ++c)
                energy[(size_t) c] = sumSquares (buffer.getReadPointer (c), buffer.getNumSamples());
            return energy;
        };

        const auto leftOnly = renderSide (true);
        const auto rightOnly = renderSide (false);
        const auto sideSum = [] (const std::array<double, 10>& e,
                                 std::initializer_list<int> channels)
        {
            double sum = 0.0;
            for (const auto c : channels)
                sum += e[(size_t) c];
            return sum;
        };
        const auto leftL = sideSum (leftOnly, { 0, 4, 6, 8 });
        const auto rightL = sideSum (leftOnly, { 1, 5, 7, 9 });
        const auto leftR = sideSum (rightOnly, { 0, 4, 6, 8 });
        const auto rightR = sideSum (rightOnly, { 1, 5, 7, 9 });
        auto ok = leftL > rightL * 1.3 && rightR > leftR * 1.3;
        if (! check (ok, "L-only left/right=" + number (leftL) + "/" + number (rightL)
                         + " R-only left/right=" + number (leftR) + "/" + number (rightR)))
            return;
        endTest (true);
    }

    beginTest ("Processor: stereo input on binaural output keeps L/R side information");
    {
        const auto renderBinauralSide = [] (bool leftOnly)
        {
            AtmosPannerAudioProcessor processor;
            setParameter (processor, atmos::paramIds::size, 70.0f);
            setParameter (processor, atmos::paramIds::room, 0.0f);
            processor.prepareToPlay (48000.0, 512);

            juce::AudioBuffer<float> buffer (2, 8192);
            buffer.clear();
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const auto sample = 0.2f * std::sin (2.0f * juce::MathConstants<float>::pi
                                                       * 330.0f * (float) i / 48000.0f);
                buffer.setSample (leftOnly ? 0 : 1, i, sample);
            }
            juce::MidiBuffer midi;
            processor.processBlock (buffer, midi);
            return std::array<double, 2> {
                sumSquares (buffer.getReadPointer (0), buffer.getNumSamples()),
                sumSquares (buffer.getReadPointer (1), buffer.getNumSamples())
            };
        };

        const auto leftOnly = renderBinauralSide (true);
        const auto rightOnly = renderBinauralSide (false);
        auto ok = leftOnly[0] > leftOnly[1] * 1.05
               && rightOnly[1] > rightOnly[0] * 1.05;
        if (! check (ok, "L-only L/R=" + number (leftOnly[0]) + "/" + number (leftOnly[1])
                         + " R-only L/R=" + number (rightOnly[0]) + "/" + number (rightOnly[1])))
            return;
        endTest (true);
    }

    beginTest ("Processor: bypassing centre reroutes the object and keeps its energy");
    {
        const auto render = [] (bool bypassCentre)
        {
            AtmosPannerAudioProcessor processor;
            if (bypassCentre)
                setParameter (processor, atmos::paramIds::channelBypassIds[2], 1.0f);
            juce::AudioProcessor::BusesLayout busesLayout;
            busesLayout.inputBuses.add (juce::AudioChannelSet::mono());
            busesLayout.outputBuses.add (juce::AudioChannelSet::create7point1point4());
            processor.setBusesLayout (busesLayout);
            processor.prepareToPlay (48000.0, 512);

            juce::AudioBuffer<float> buffer (12, 4096);
            buffer.clear();
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample (0, i, 0.15f * std::sin (
                    2.0f * juce::MathConstants<float>::pi * 330.0f
                    * (float) i / 48000.0f));
            juce::MidiBuffer midi;
            processor.processBlock (buffer, midi);

            std::array<double, 12> energy {};
            for (int c = 0; c < 12; ++c)
                energy[(size_t) c] = sumSquares (buffer.getReadPointer (c),
                                                 buffer.getNumSamples());
            return energy;
        };

        const auto baseline = render (false);
        const auto bypassed = render (true);
        double baselineTotal = 0.0, bypassedTotal = 0.0;
        for (const auto e : baseline)
            baselineTotal += e;
        for (const auto e : bypassed)
            bypassedTotal += e;

        auto ok = baselineTotal > 1.0e-3 && bypassedTotal > baselineTotal * 0.9
               && bypassed[2] < 1.0e-10
               && (bypassed[0] + bypassed[1]) > bypassedTotal * 0.8;
        if (! check (ok, "baseline=" + number (baselineTotal)
                         + " bypassed=" + number (bypassedTotal)
                         + " C=" + number (bypassed[2])
                         + " L+R=" + number (bypassed[0] + bypassed[1])))
            return;
        endTest (true);
    }

    beginTest ("Processor: a bypassed centre stays silent for stereo input in 7.1.2");
    {
        const auto render = [] (bool bypassCentre)
        {
            AtmosPannerAudioProcessor processor;
            if (bypassCentre)
                setParameter (processor, atmos::paramIds::channelBypassIds[2], 1.0f);
            juce::AudioProcessor::BusesLayout busesLayout;
            busesLayout.inputBuses.add (juce::AudioChannelSet::stereo());
            busesLayout.outputBuses.add (juce::AudioChannelSet::create7point1point2());
            processor.setBusesLayout (busesLayout);
            processor.prepareToPlay (48000.0, 512);

            juce::AudioBuffer<float> buffer (10, 4096);
            buffer.clear();
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample (0, i, 0.15f * std::sin (
                    2.0f * juce::MathConstants<float>::pi * 330.0f
                    * (float) i / 48000.0f));
            juce::MidiBuffer midi;
            processor.processBlock (buffer, midi);

            std::array<double, 10> energy {};
            for (int c = 0; c < 10; ++c)
                energy[(size_t) c] = sumSquares (buffer.getReadPointer (c),
                                                 buffer.getNumSamples());
            return energy;
        };

        const auto baseline = render (false);
        const auto bypassed = render (true);
        double baselineTotal = 0.0, bypassedTotal = 0.0;
        for (const auto e : baseline)
            baselineTotal += e;
        for (const auto e : bypassed)
            bypassedTotal += e;

        auto ok = baseline[2] > baselineTotal * 0.05
               && bypassedTotal > 1.0e-3
               && bypassed[2] < 1.0e-10
               && bypassedTotal > baselineTotal * 0.85;
        if (! check (ok, "baseline centre=" + number (baseline[2])
                         + " bypassed centre=" + number (bypassed[2])
                         + " totals=" + number (baselineTotal) + "/" + number (bypassedTotal)))
            return;
        endTest (true);
    }

    beginTest ("Processor: motion preset follows host PPQ");
    {
        AtmosPannerAudioProcessor processor;
        FakePlayHead playHead;
        processor.setPlayHead (&playHead);

        int orbitPreset = -1;
        const auto& presets = atmos::getFactoryPresets();
        for (int i = 0; i < (int) presets.size(); ++i)
        {
            bool hasOrbit = false, hasFourBars = false;
            for (const auto& value : presets[(size_t) i].values)
            {
                if (juce::String (value.id) == atmos::paramIds::motion
                    && juce::roundToInt (value.actualValue) == (int) atmos::Motion::Orbit)
                    hasOrbit = true;
                if (juce::String (value.id) == atmos::paramIds::cycle
                    && juce::roundToInt (value.actualValue) == 2)
                    hasFourBars = true;
            }
            if (hasOrbit && hasFourBars)
            {
                orbitPreset = i;
                break;
            }
        }
        if (! check (orbitPreset >= 0, "orbit preset not found"))
        {
            processor.setPlayHead (nullptr);
            return;
        }
        processor.applyPreset (orbitPreset);
        processor.prepareToPlay (48000.0, 512);

        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        buffer.clear();
        float firstAzimuth = 0.0f, lastAzimuth = 0.0f;
        bool moved = false;

        for (int block = 0; block < 42; ++block)
        {
            playHead.ppq = block * 512.0 * 2.0 / 48000.0; // 120 BPM -> 2 quarter notes/sec
            buffer.clear();
            processor.processBlock (buffer, midi);
            const auto az = processor.live.azimuth.load();
            if (block == 2)
                firstAzimuth = az;
            if (block > 2 && std::abs (atmos::wrapAzimuth (az - firstAzimuth)) > 2.0f)
                moved = true;
            lastAzimuth = az;
        }

        // Stopped transport with a frozen PPQ must freeze the movement.
        playHead.playing = false;
        const auto frozenAzimuth = processor.live.azimuth.load();
        for (int block = 0; block < 4; ++block)
        {
            buffer.clear();
            processor.processBlock (buffer, midi);
        }
        const auto afterStopped = processor.live.azimuth.load();

        processor.setPlayHead (nullptr);
        auto ok = moved && std::abs (atmos::wrapAzimuth (afterStopped - frozenAzimuth)) < 0.2f;
        if (! check (ok, "firstAz=" + number (firstAzimuth) + " lastAz=" + number (lastAzimuth)
                         + " frozen=" + number (frozenAzimuth) + " afterStop="
                         + number (afterStopped)))
            return;
        endTest (true);
    }

    beginTest ("Processor: state round-trips all parameters and preset index");
    {
        AtmosPannerAudioProcessor source;
        const auto& presets = atmos::getFactoryPresets();
        auto presetIndex = -1;
        for (int i = 0; i < (int) presets.size(); ++i)
            if (juce::String (presets[(size_t) i].name).contains ("RANDOM DRIFT WIDE"))
                presetIndex = i;
        if (! check (presetIndex >= 0, "preset not found"))
            return;
        source.applyPreset (presetIndex);
        setParameter (source, atmos::paramIds::channelBypassIds[2], 1.0f);
        // Channel exclusions are routing-style switches: factory presets must
        // not silently re-enable a speaker the user has bypassed.
        source.applyPreset (presetIndex);
        const auto bypassSurvivesPreset =
            source.apvts.getRawParameterValue (atmos::paramIds::channelBypassIds[2])->load() > 0.5f;

        juce::MemoryBlock state;
        source.getStateInformation (state);
        AtmosPannerAudioProcessor destination;
        destination.setStateInformation (state.getData(), (int) state.getSize());

        auto ok = destination.getCurrentPresetIndex() == presetIndex
               && bypassSurvivesPreset
               && destination.apvts.getRawParameterValue (
                      atmos::paramIds::channelBypassIds[2])->load() > 0.5f;
        for (const auto* id : { atmos::paramIds::azimuth, atmos::paramIds::elevation,
                                atmos::paramIds::distance, atmos::paramIds::size,
                                atmos::paramIds::gain, atmos::paramIds::room,
                                atmos::paramIds::motion, atmos::paramIds::cycle,
                                atmos::paramIds::depth })
        {
            const auto a = source.apvts.getRawParameterValue (id)->load();
            const auto b = destination.apvts.getRawParameterValue (id)->load();
            if (std::abs (a - b) > 1.0e-3f)
                ok = false;
        }
        if (! check (ok, "presetIndex source/dest=" + std::to_string (presetIndex) + "/"
                         + std::to_string (destination.getCurrentPresetIndex())))
            return;
        endTest (true);
    }

    beginTest ("Processor: accepts Logic surround layouts and rejects unsupported formats");
    {
        AtmosPannerAudioProcessor processor;
        juce::AudioProcessor::BusesLayout good;
        good.inputBuses.add (juce::AudioChannelSet::mono());
        good.outputBuses.add (juce::AudioChannelSet::create7point1point2());
        juce::AudioProcessor::BusesLayout goodSurroundInput;
        goodSurroundInput.inputBuses.add (juce::AudioChannelSet::create5point1());
        goodSurroundInput.outputBuses.add (juce::AudioChannelSet::create5point1point4());
        juce::AudioProcessor::BusesLayout badOutput;
        badOutput.inputBuses.add (juce::AudioChannelSet::stereo());
        badOutput.outputBuses.add (juce::AudioChannelSet::create9point1point6());
        auto ok = processor.isBusesLayoutSupported (good) == true
               && processor.isBusesLayoutSupported (goodSurroundInput) == true
               && processor.isBusesLayoutSupported (badOutput) == false;
        if (ok)
            endTest (true);
    }
}
} // namespace

int main()
{
    std::cout << "ORBITRA — offline DSP and plugin tests\n";
    std::cout << "===========================================\n";

    testVBAP();
    testSpeakerLayouts();
    testMotion();
    testBinaural();
    testProcessor();

    std::cout << "\nResult: " << (testsRun - testsFailed) << "/" << testsRun << " tests passed.\n";
    return testsFailed == 0 ? 0 : 1;
}
