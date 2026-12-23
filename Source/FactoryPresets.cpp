#include "FactoryPresets.h"
#include <string>

namespace atmos
{
namespace
{
std::vector<FactoryPreset> makePresets()
{
    using namespace paramIds;
    namespace d = defaults;
    std::vector<FactoryPreset> p;

    auto add = [&p] (const char* name, const char* category, const char* description,
                     std::initializer_list<PresetValue> v)
    {
        p.push_back ({ name, category, description, std::vector<PresetValue> (v) });
    };

    // ---------------------------------------------------------------- Static
    add ("INIT - CENTRE", "POSITION",
         "The neutral starting point: a small object straight ahead at 1.2 m.",
         {});

    add ("10 O'CLOCK", "POSITION",
         "Front-left object with a tight image.",
         { { azimuth, -60.0f }, { distance, 1.2f }, { size, 14.0f } });

    add ("2 O'CLOCK", "POSITION",
         "Front-right object with a tight image.",
         { { azimuth, 60.0f }, { distance, 1.2f }, { size, 14.0f } });

    add ("HARD LEFT", "POSITION",
         "A focused object on the left side of the listener.",
         { { azimuth, -90.0f }, { distance, 1.5f }, { size, 18.0f }, { gain, -2.0f } });

    add ("HARD RIGHT", "POSITION",
         "A focused object on the right side of the listener.",
         { { azimuth, 90.0f }, { distance, 1.5f }, { size, 18.0f }, { gain, -2.0f } });

    add ("REAR LEFT", "POSITION",
         "Behind and to the left, with a little more room.",
         { { azimuth, -135.0f }, { elevation, 10.0f }, { distance, 2.0f },
           { size, 18.0f }, { room, 28.0f }, { gain, -2.0f } });

    add ("REAR RIGHT", "POSITION",
         "Behind and to the right, with a little more room.",
         { { azimuth, 135.0f }, { elevation, 10.0f }, { distance, 2.0f },
           { size, 18.0f }, { room, 28.0f }, { gain, -2.0f } });

    add ("OVERHEAD", "POSITION",
         "Directly above the listener.",
         { { azimuth, 0.0f }, { elevation, 75.0f }, { distance, 1.6f },
           { size, 18.0f }, { gain, -2.0f } });

    add ("TOP FRONT LEFT", "POSITION",
         "The front-left height speaker in a 7.1.4 field.",
         { { azimuth, -45.0f }, { elevation, 48.0f }, { distance, 1.8f },
           { size, 18.0f }, { room, 22.0f }, { gain, -2.0f } });

    add ("WIDE & DIFFUSE", "POSITION",
         "A broad object with a large, enveloping image.",
         { { azimuth, 0.0f }, { elevation, 20.0f }, { distance, 1.8f },
           { size, 75.0f }, { room, 35.0f }, { gain, -4.0f } });

    add ("FAR ROOM", "POSITION",
         "A distant object with air absorption and a long room tail.",
         { { azimuth, -15.0f }, { elevation, 10.0f }, { distance, 4.5f },
           { size, 28.0f }, { gain, 2.0f }, { room, 52.0f }, { depth, 70.0f } });

    add ("INTIMATE CENTRE", "POSITION",
         "Very close, very dry and very focused.",
         { { azimuth, 0.0f }, { elevation, 0.0f }, { distance, 0.6f },
           { size, 0.0f }, { gain, -1.0f }, { room, 5.0f } });

    add ("BACK WIDE", "POSITION",
         "A wide object behind the listener, useful for ambience sends.",
         { { azimuth, 165.0f }, { elevation, 15.0f }, { distance, 2.5f },
           { size, 55.0f }, { room, 32.0f }, { gain, -4.0f } });

    // ------------------------------------------------------------ Automation
    add ("AUTO - ORBIT / 4 BARS", "AUTOMATION",
         "One smooth turn every four bars with breathing height and distance.",
         { { motion, (float) Motion::Orbit }, { cycle, 2.0f }, { depth, 90.0f },
           { elevation, 5.0f }, { distance, 1.4f }, { size, 18.0f },
           { gain, -1.0f }, { room, 20.0f } });

    add ("AUTO - ORBIT / 2 BARS", "AUTOMATION",
         "A quicker orbit, useful for rhythmic objects and percussion.",
         { { motion, (float) Motion::Orbit }, { cycle, 1.0f }, { depth, 78.0f },
           { azimuth, 15.0f }, { elevation, 10.0f }, { distance, 1.4f },
           { size, 14.0f }, { gain, -2.0f }, { room, 18.0f } });

    add ("AUTO - ORBIT / 8 BARS", "AUTOMATION",
         "A slow, wide cinematic orbit.",
         { { motion, (float) Motion::Orbit }, { cycle, 3.0f }, { depth, 100.0f },
           { azimuth, 30.0f }, { elevation, 12.0f }, { distance, 1.8f },
           { size, 28.0f }, { gain, -2.0f }, { room, 28.0f } });

    add ("AUTO - FIGURE EIGHT / 4 BARS", "AUTOMATION",
         "Side-to-side and up-and-down in a looping figure of eight.",
         { { motion, (float) Motion::FigureEight }, { cycle, 2.0f }, { depth, 100.0f },
           { azimuth, 0.0f }, { elevation, 20.0f }, { distance, 1.3f },
           { size, 17.0f }, { gain, -1.0f }, { room, 20.0f } });

    add ("AUTO - FIGURE EIGHT / 2 BARS", "AUTOMATION",
         "A more animated figure of eight with a slightly wider object.",
         { { motion, (float) Motion::FigureEight }, { cycle, 1.0f }, { depth, 86.0f },
           { elevation, 24.0f }, { distance, 1.3f }, { size, 23.0f },
           { gain, -2.0f }, { room, 21.0f } });

    add ("AUTO - LEFT / RIGHT / 2 BARS", "AUTOMATION",
         "A classic tempo-locked left-to-right pendulum.",
         { { motion, (float) Motion::LeftRight }, { cycle, 1.0f }, { depth, 95.0f },
           { elevation, 10.0f }, { distance, 1.2f }, { size, 14.0f },
           { gain, -1.0f }, { room, 16.0f } });

    add ("AUTO - LEFT / RIGHT / 4 BARS", "AUTOMATION",
         "A slower, broader left-to-right sweep.",
         { { motion, (float) Motion::LeftRight }, { cycle, 2.0f }, { depth, 100.0f },
           { elevation, 5.0f }, { distance, 1.5f }, { size, 22.0f },
           { gain, -2.0f }, { room, 23.0f } });

    add ("AUTO - FRONT / BACK / 4 BARS", "AUTOMATION",
         "A front-to-back arc over the top of the listener.",
         { { motion, (float) Motion::FrontBack }, { cycle, 2.0f }, { depth, 100.0f },
           { azimuth, 0.0f }, { elevation, 0.0f }, { distance, 1.5f },
           { size, 20.0f }, { gain, -2.0f }, { room, 27.0f } });

    add ("AUTO - FRONT / BACK / 8 BARS", "AUTOMATION",
         "A slower, more spacious front-to-back arc over the head.",
         { { motion, (float) Motion::FrontBack }, { cycle, 3.0f }, { depth, 90.0f },
           { distance, 1.7f }, { size, 28.0f }, { gain, -3.0f }, { room, 31.0f } });

    add ("AUTO - ELEVATION RIDE / 4 BARS", "AUTOMATION",
         "A front-left object rising toward the ceiling and returning.",
         { { motion, (float) Motion::ElevationRide }, { cycle, 2.0f }, { depth, 100.0f },
           { azimuth, -25.0f }, { elevation, 0.0f }, { distance, 1.4f },
           { size, 22.0f }, { gain, -2.0f }, { room, 22.0f } });

    add ("AUTO - OVERHEAD ORBIT / 4 BARS", "AUTOMATION",
         "A wide circle high above the listening position.",
         { { motion, (float) Motion::OverheadOrbit }, { cycle, 2.0f }, { depth, 92.0f },
           { elevation, 0.0f }, { distance, 1.6f }, { size, 20.0f },
           { gain, -2.0f }, { room, 24.0f } });

    add ("AUTO - SPIRAL / 8 BARS", "AUTOMATION",
         "Two turns around the listener while climbing, then sinking back.",
         { { motion, (float) Motion::Spiral }, { cycle, 3.0f }, { depth, 100.0f },
           { elevation, 0.0f }, { distance, 1.6f }, { size, 25.0f },
           { gain, -3.0f }, { room, 27.0f } });

    add ("AUTO - DIAGONAL SWEEP / 4 BARS", "AUTOMATION",
         "An elliptical left/right and up/down sweep set at 25 degrees.",
         { { motion, (float) Motion::DiagonalSweep }, { cycle, 2.0f }, { depth, 95.0f },
           { elevation, 25.0f }, { distance, 1.4f }, { size, 20.0f },
           { gain, -2.0f }, { room, 20.0f } });

    add ("AUTO - RANDOM DRIFT / 8 BARS", "AUTOMATION",
         "A looping, organic three-dimensional drift.",
         { { motion, (float) Motion::RandomDrift }, { cycle, 3.0f }, { depth, 85.0f },
           { elevation, 20.0f }, { distance, 1.6f }, { size, 25.0f },
           { gain, -3.0f }, { room, 25.0f } });

    add ("AUTO - RANDOM DRIFT WIDE / 16 BARS", "AUTOMATION",
         "A long, gently wandering, very spacious drift.",
         { { motion, (float) Motion::RandomDrift }, { cycle, 4.0f }, { depth, 100.0f },
           { elevation, 22.0f }, { distance, 1.8f }, { size, 45.0f },
           { gain, -4.0f }, { room, 35.0f } });

    add ("AUTO - WIDE SWING / 2 BARS", "AUTOMATION",
         "A big, fast pendulum: wide in azimuth, height and distance.",
         { { motion, (float) Motion::WideSwing }, { cycle, 1.0f }, { depth, 100.0f },
           { elevation, 10.0f }, { distance, 1.4f }, { size, 30.0f },
           { gain, -3.0f }, { room, 24.0f } });

    // ------------------------------------------------ Stepped jump / flash
    add ("AUTO - CORNER JUMPS / 2 BARS", "AUTOMATION",
         "Eight tempo-locked jumps between opposing corners and elevated lights.",
         { { motion, (float) Motion::StepCorners }, { cycle, 1.0f }, { depth, 100.0f },
           { elevation, 5.0f }, { distance, 1.5f }, { size, 16.0f },
           { gain, -2.0f }, { room, 20.0f } });

    add ("AUTO - CORNER JUMPS / 4 BARS", "AUTOMATION",
         "A slower, wider corner-to-corner jump sequence for bigger sections.",
         { { motion, (float) Motion::StepCorners }, { cycle, 2.0f }, { depth, 88.0f },
           { elevation, 5.0f }, { distance, 1.5f }, { size, 20.0f },
           { gain, -2.0f }, { room, 22.0f } });

    add ("AUTO - LEFT / RIGHT SNAP / 1 BAR", "AUTOMATION",
         "Fast side-to-side snaps with quick height and distance flips.",
         { { motion, (float) Motion::StepLeftRight }, { cycle, 0.0f }, { depth, 100.0f },
           { elevation, 10.0f }, { distance, 1.3f }, { size, 12.0f },
           { gain, -2.0f }, { room, 14.0f } });

    add ("AUTO - TOP / DOWN SNAP / 2 BARS", "AUTOMATION",
         "Alternating floor and ceiling flashes, with occasional rear hits.",
         { { motion, (float) Motion::StepHeights }, { cycle, 1.0f }, { depth, 100.0f },
           { elevation, 10.0f }, { distance, 1.5f }, { size, 18.0f },
           { gain, -3.0f }, { room, 22.0f } });

    add ("AUTO - TELEPORT / 2 BARS", "AUTOMATION",
         "Sixteen random-looking teleports around the listening position.",
         { { motion, (float) Motion::StepTeleport }, { cycle, 1.0f }, { depth, 100.0f },
           { elevation, 15.0f }, { distance, 1.5f }, { size, 22.0f },
           { gain, -3.0f }, { room, 24.0f } });

    add ("AUTO - TELEPORT / 4 BARS", "AUTOMATION",
         "A slower, wider and more spacious teleport pattern.",
         { { motion, (float) Motion::StepTeleport }, { cycle, 2.0f }, { depth, 95.0f },
           { elevation, 15.0f }, { distance, 1.5f }, { size, 26.0f },
           { gain, -3.0f }, { room, 28.0f } });

    add ("AUTO - STAIR HELIX / 4 BARS", "AUTOMATION",
         "Eight discrete jumps climbing clockwise around a helical staircase.",
         { { motion, (float) Motion::StepHelix }, { cycle, 2.0f }, { depth, 100.0f },
           { elevation, 10.0f }, { distance, 1.4f }, { size, 18.0f },
           { gain, -2.0f }, { room, 20.0f } });

    add ("AUTO - STROBE / 1 BAR", "AUTOMATION",
         "Fast left/right flashes between two heights and two distances.",
         { { motion, (float) Motion::StepStrobe }, { cycle, 0.0f }, { depth, 100.0f },
           { elevation, 10.0f }, { distance, 1.4f }, { size, 10.0f },
           { gain, -3.0f }, { room, 12.0f } });

    add ("AUTO - STROBE / 2 BARS", "AUTOMATION",
         "The strobe pattern at half speed with a little more room.",
         { { motion, (float) Motion::StepStrobe }, { cycle, 1.0f }, { depth, 90.0f },
           { elevation, 15.0f }, { distance, 1.5f }, { size, 14.0f },
           { gain, -3.0f }, { room, 16.0f } });

    add ("AUTO - DOUBLE-TAP FLASH / 2 BARS", "AUTOMATION",
         "Paired flickers: A-B-A-B, then jump to the next position pair.",
         { { motion, (float) Motion::StepDoubleTap }, { cycle, 1.0f }, { depth, 95.0f },
           { elevation, 10.0f }, { distance, 1.4f }, { size, 16.0f },
           { gain, -2.0f }, { room, 18.0f } });

    // Append only. Existing sessions store the factory index.
    for (int i = 0; i < phraseCount; ++i)
    {
        const auto& f = phrases[i];
        add (f.name, banks[i/8], f.note,
             {{ "phrase", (float)(i+1) }, { cycle, (float)f.cycle }, { depth, f.depth },
              { azimuth, f.az }, { elevation, f.el }, { distance, f.metres },
              { size, f.spread }, { gain, -1.f }, { room, f.room }});
    }
    return p;
}
} // namespace

const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const auto presets = makePresets();
    return presets;
}

std::vector<PresetValue> getPresetAsFullValues (const FactoryPreset& preset)
{
    std::vector<PresetValue> full {
        { paramIds::azimuth, defaults::azimuth },
        { paramIds::elevation, defaults::elevation },
        { paramIds::distance, defaults::distance },
        { paramIds::size, defaults::size },
        { paramIds::gain, defaults::gain },
        { paramIds::room, defaults::room },
        { paramIds::motion, (float) defaults::motion },
        { paramIds::cycle, (float) defaults::cycle },
        { paramIds::depth, defaults::depth },
        { "phrase", 0.f }
    };

    for (const auto& overrideValue : preset.values)
    {
        bool replaced = false;
        for (auto& v : full)
        {
            if (std::string (v.id) == overrideValue.id)
            {
                v.actualValue = overrideValue.actualValue;
                replaced = true;
                break;
            }
        }
        if (! replaced)
            full.push_back (overrideValue);
    }
    return full;
}

} // namespace atmos
