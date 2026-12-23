#pragma once

#include "SpatialMath.h"
#include <array>
#include <vector>

namespace atmos
{
/** Vector Base Amplitude Panning for each supported speaker layout.

    A triangulation is built for every surround layout at construction. The
    returned gains are amplitude gains in the layout's output-channel order and
    have unit total energy (the LFE channel is always silent). The Binaural
    layout is not a speaker layout; passing it falls back to 7.1.4 geometry.
*/
class VBAP
{
public:
    VBAP();

    std::array<float, kSpeakerCount> computeGains (OutputLayout layout,
                                                    float azimuthDeg,
                                                    float elevationDeg,
                                                    float size01) const noexcept;

    /** Convenience overload for the 7.1.4 layout. */
    std::array<float, kSpeakerCount> computeGains (float azimuthDeg,
                                                    float elevationDeg,
                                                    float size01) const noexcept;

    std::array<float, kSpeakerCount> computePointGains (OutputLayout layout,
                                                         float azimuthDeg,
                                                         float elevationDeg) const noexcept;

    /** Convenience overload for the 7.1.4 layout. */
    std::array<float, kSpeakerCount> computePointGains (float azimuthDeg,
                                                         float elevationDeg) const noexcept;

private:
    struct Triangle
    {
        int a = 0;
        int b = 0;
        int c = 0;
        Vec3 row0 {}, row1 {}, row2 {};
    };

    struct LayoutGeometry
    {
        std::vector<Triangle> triangles;
        std::array<bool, kSpeakerCount> active {};
        int activeCount = 0;
        /** Azimuth-sorted active channels, used for 2-D panning in layouts
            without height speakers. */
        std::vector<std::pair<float, int>> azimuthOrder;
    };

    std::array<LayoutGeometry, kLayoutCount> geometry;

    void buildGeometry();
    std::array<float, kSpeakerCount> fallbackGains (int layoutIndex,
                                                     const Vec3& direction) const noexcept;
    std::array<float, kSpeakerCount> planarGains (int layoutIndex,
                                                   float azimuthDeg) const noexcept;
};

} // namespace atmos
