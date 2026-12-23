#pragma once

#include <array>
#include <cmath>

namespace atmos
{
constexpr int kSpeakerCount = 12;       // maximum output channels / meters
constexpr int kSpeakerTypeCount = 14;   // 7.1.4 speakers + top-side pair
constexpr int kLfeChannel = 3;

constexpr float kMinDistance = 0.5f;
constexpr float kMaxDistance = 5.0f;
constexpr float kMinElevation = 0.0f;
constexpr float kMaxElevation = 90.0f;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kRadToDeg = 180.0f / kPi;

struct Vec3
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

/** A point in the listener's frame.

    +X is right, +Y is forward, +Z is up. Azimuth is measured clockwise from
    straight ahead, so +90 degrees is hard right and -90 degrees is hard left.
*/
struct SpatialPosition
{
    float azimuthDeg = 0.0f;
    float elevationDeg = 0.0f;
    float distanceM = 1.0f;
};

inline float clamp01 (float v) noexcept
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

inline float clampValue (float v, float lo, float hi) noexcept
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/** Wraps an azimuth into [-180, 180). */
inline float wrapAzimuth (float degrees) noexcept
{
    degrees = std::fmod (degrees + 180.0f, 360.0f);
    if (degrees < 0.0f)
        degrees += 360.0f;
    return degrees - 180.0f;
}

/** Wraps a phase into [0, 1). */
inline float wrapUnit (double value) noexcept
{
    value = std::fmod (value, 1.0);
    if (value < 0.0)
        value += 1.0;
    return (float) value;
}

/** Distance level law shared by the binaural and speaker render paths.
    Distances from 0.5 m to 1 m are kept at unity; beyond 1 m the level follows
    a 1/d law (so 2 m is -6 dB and 5 m is -14 dB).
*/
inline float distanceGainFor (float distanceM) noexcept
{
    return 1.0f / (distanceM > 1.0f ? distanceM : 1.0f);
}

inline Vec3 directionFromAngles (float azimuthDeg, float elevationDeg) noexcept
{
    const auto az = azimuthDeg * kDegToRad;
    const auto el = elevationDeg * kDegToRad;
    const auto ce = std::cos (el);
    return { ce * std::sin (az), ce * std::cos (az), std::sin (el) };
}

inline SpatialPosition anglesFromDirection (const Vec3& d, float distanceM = 1.0f) noexcept
{
    SpatialPosition p;
    p.azimuthDeg = std::atan2 (d.x, d.y) * kRadToDeg;
    p.elevationDeg = std::atan2 (d.z, std::sqrt (d.x * d.x + d.y * d.y)) * kRadToDeg;
    p.distanceM = distanceM;
    return p;
}

/** Canonical speaker types. The first twelve positions are the 7.1.4 layout;
    the last two are the top-side pair used by 7.1.2 and 5.1.2. 7.1.2 is a bed
    format allowed by Logic's Dolby Atmos projects; 5.1.2 is also supported by
    CoreAudio and the plugin.
*/
enum class SpeakerType : int
{
    Left = 0,
    Right,
    Centre,
    Lfe,
    LeftSide,
    RightSide,
    LeftRear,
    RightRear,
    TopFrontLeft,
    TopFrontRight,
    TopRearLeft,
    TopRearRight,
    TopSideLeft,
    TopSideRight
};

struct SpeakerInfo
{
    const char* shortName;
    const char* longName;
    float azimuthDeg;
    float elevationDeg;
    bool spatial;
};

/** Channel order matches JUCE's AudioChannelSet::create7point1point4().

    L, R, C, LFE, Lss, Rss, Lsr, Rsr, Tfl, Tfr, Trl, Trr.
    LFE is intentionally never fed by the object panner: in an immersive mix
    LFE is a bed channel, not a panned object destination.
*/
inline const std::array<SpeakerInfo, kSpeakerTypeCount>& getSpeakerTable() noexcept
{
    static const std::array<SpeakerInfo, kSpeakerTypeCount> speakers {{
        { "L",   "Front Left",       -30.0f, 0.0f,  true  },
        { "R",   "Front Right",       30.0f, 0.0f,  true  },
        { "C",   "Centre",             0.0f, 0.0f,  true  },
        { "LFE", "Low Frequency FX",   0.0f, 0.0f,  false },
        { "Ls",  "Left Side",        -90.0f, 0.0f,  true  },
        { "Rs",  "Right Side",        90.0f, 0.0f,  true  },
        { "Lrs", "Left Rear",       -150.0f, 0.0f,  true  },
        { "Rrs", "Right Rear",       150.0f, 0.0f,  true  },
        { "Tfl", "Top Front Left",   -45.0f, 45.0f, true  },
        { "Tfr", "Top Front Right",   45.0f, 45.0f, true  },
        { "Trl", "Top Rear Left",   -135.0f, 45.0f, true  },
        { "Trr", "Top Rear Right",   135.0f, 45.0f, true  },
        { "Tsl", "Top Side Left",    -90.0f, 45.0f, true  },
        { "Tsr", "Top Side Right",    90.0f, 45.0f, true  }}
    };
    return speakers;
}

enum class OutputLayout : int
{
    Binaural = 0,
    SevenOneFour,
    SevenOneTwo,
    FiveOneFour,
    FiveOneTwo,
    SevenOne,
    FiveOne,
    Count
};

constexpr int kLayoutCount = static_cast<int> (OutputLayout::Count);
constexpr int kSurroundLayoutCount = kLayoutCount - 1;

struct LayoutInfo
{
    const char* name;
    const char* description;
    int numChannels;
    std::array<int, kSpeakerCount> speakerTypes;
};

inline std::array<int, kSpeakerCount> makeSpeakerOrder (std::initializer_list<int> values) noexcept
{
    std::array<int, kSpeakerCount> result;
    result.fill (-1);
    int index = 0;
    for (const auto value : values)
        if (index < kSpeakerCount)
            result[(size_t) index++] = value;
    return result;
}

/** All output layouts accepted by the plugin.

    Binaural is stereo headphone output. The other entries are native Logic
    Pro surround formats; in particular, 7.1.2 is a bed format allowed by
    Logic's Dolby Atmos projects, while 7.1.4 is available for normal surround
    projects. Channel order follows JUCE's AudioChannelSet factories.
*/
inline const std::array<LayoutInfo, kLayoutCount>& getLayoutTable() noexcept
{
    using T = SpeakerType;
    static const std::array<LayoutInfo, kLayoutCount> layouts {{
        { "BINAURAL", "Binaural stereo (L / R)",
          2,
          makeSpeakerOrder ({ (int) T::Left, (int) T::Right }) },
        { "7.1.4", "7.1.4 surround",
          12,
          makeSpeakerOrder ({ (int) T::Left, (int) T::Right, (int) T::Centre, (int) T::Lfe,
                              (int) T::LeftSide, (int) T::RightSide, (int) T::LeftRear,
                              (int) T::RightRear, (int) T::TopFrontLeft, (int) T::TopFrontRight,
                              (int) T::TopRearLeft, (int) T::TopRearRight }) },
        { "7.1.2", "7.1.2 surround (Logic Atmos / bed format)",
          10,
          makeSpeakerOrder ({ (int) T::Left, (int) T::Right, (int) T::Centre, (int) T::Lfe,
                              (int) T::LeftSide, (int) T::RightSide, (int) T::LeftRear,
                              (int) T::RightRear, (int) T::TopSideLeft, (int) T::TopSideRight }) },
        { "5.1.4", "5.1.4 surround",
          10,
          makeSpeakerOrder ({ (int) T::Left, (int) T::Right, (int) T::Centre, (int) T::Lfe,
                              (int) T::LeftSide, (int) T::RightSide, (int) T::TopFrontLeft,
                              (int) T::TopFrontRight, (int) T::TopRearLeft, (int) T::TopRearRight }) },
        { "5.1.2", "5.1.2 surround (Logic Atmos / bed format)",
          8,
          makeSpeakerOrder ({ (int) T::Left, (int) T::Right, (int) T::Centre, (int) T::Lfe,
                              (int) T::LeftSide, (int) T::RightSide, (int) T::TopSideLeft,
                              (int) T::TopSideRight }) },
        { "7.1", "7.1 surround",
          8,
          makeSpeakerOrder ({ (int) T::Left, (int) T::Right, (int) T::Centre, (int) T::Lfe,
                              (int) T::LeftSide, (int) T::RightSide, (int) T::LeftRear,
                              (int) T::RightRear }) },
        { "5.1", "5.1 surround",
          6,
          makeSpeakerOrder ({ (int) T::Left, (int) T::Right, (int) T::Centre, (int) T::Lfe,
                              (int) T::LeftSide, (int) T::RightSide }) }
    }};
    return layouts;
}

inline bool layoutIsBinaural (int layoutIndex) noexcept
{
    return layoutIndex <= (int) OutputLayout::Binaural;
}

inline const LayoutInfo& getLayoutInfo (int layoutIndex) noexcept
{
    const auto& table = getLayoutTable();
    return table[(size_t) clampValue ((float) layoutIndex, 0.0f,
                                      (float) kLayoutCount - 1.0f)];
}

inline bool layoutHasHeightSpeakers (int layoutIndex) noexcept
{
    const auto& layout = getLayoutInfo (layoutIndex);
    for (int channel = 0; channel < layout.numChannels; ++channel)
    {
        const auto speakerType = layout.speakerTypes[(size_t) channel];
        if (speakerType >= 0 && getSpeakerTable()[(size_t) speakerType].elevationDeg > 0.5f)
            return true;
    }
    return false;
}

} // namespace atmos
