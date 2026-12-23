#pragma once

namespace atmos
{
namespace paramIds
{
inline constexpr const char* azimuth   = "azimuth";
inline constexpr const char* elevation = "elevation";
inline constexpr const char* distance  = "distance";
inline constexpr const char* size      = "size";
inline constexpr const char* gain      = "gain";
inline constexpr const char* room      = "room";
inline constexpr const char* motion    = "motion";
inline constexpr const char* cycle     = "cycle";
inline constexpr const char* depth     = "depth";

inline constexpr const char* channelBypassIds[12] = {
    "bypassCh1", "bypassCh2", "bypassCh3", "bypassCh4",
    "bypassCh5", "bypassCh6", "bypassCh7", "bypassCh8",
    "bypassCh9", "bypassCh10", "bypassCh11", "bypassCh12"
};
}

namespace defaults
{
inline constexpr float azimuth   = 0.0f;
inline constexpr float elevation = 0.0f;
inline constexpr float distance  = 1.2f;
inline constexpr float size      = 12.0f;
inline constexpr float gain      = -1.0f;
inline constexpr float room      = 16.0f;
inline constexpr float depth     = 100.0f;
inline constexpr int   motion    = 0; // Motion::Off
inline constexpr int   cycle     = 2; // 4 bars
}

namespace ranges
{
inline constexpr float azimuthMin = -180.0f, azimuthMax = 180.0f;
inline constexpr float elevationMin = 0.0f, elevationMax = 90.0f;
inline constexpr float distanceMin = 0.5f, distanceMax = 5.0f;
inline constexpr float sizeMin = 0.0f, sizeMax = 100.0f;
inline constexpr float gainMin = -24.0f, gainMax = 12.0f;
inline constexpr float roomMin = 0.0f, roomMax = 100.0f;
inline constexpr float depthMin = 0.0f, depthMax = 100.0f;
}
} // namespace atmos
