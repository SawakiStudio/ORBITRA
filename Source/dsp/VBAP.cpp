#include "VBAP.h"
#include <algorithm>
#include <cmath>

namespace atmos
{
namespace
{
struct Vec3d { double x, y, z; };

Vec3d toDouble (const Vec3& v) { return { v.x, v.y, v.z }; }
Vec3d operator- (const Vec3d& a, const Vec3d& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
Vec3d operator* (const Vec3d& a, double s) { return { a.x * s, a.y * s, a.z * s }; }
double dot (const Vec3d& a, const Vec3d& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3d cross (const Vec3d& a, const Vec3d& b)
{
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}
double length (const Vec3d& a) { return std::sqrt (dot (a, a)); }
} // namespace

VBAP::VBAP()
{
    buildGeometry();
}

void VBAP::buildGeometry()
{
    const auto& speakerTable = getSpeakerTable();
    const auto& layoutTable = getLayoutTable();

    // Layout 0 is binaural and intentionally has no speaker triangulation.
    for (int layoutIndex = 1; layoutIndex < kLayoutCount; ++layoutIndex)
    {
        auto& geometryForLayout = geometry[(size_t) layoutIndex];
        const auto& layout = layoutTable[(size_t) layoutIndex];
        std::array<Vec3d, kSpeakerCount> directions {};

        for (int channel = 0; channel < layout.numChannels; ++channel)
        {
            const auto speakerType = layout.speakerTypes[(size_t) channel];
            if (speakerType < 0)
                continue;
            const auto& speaker = speakerTable[(size_t) speakerType];
            if (! speaker.spatial)
                continue;
            geometryForLayout.active[(size_t) channel] = true;
            ++geometryForLayout.activeCount;
            directions[(size_t) channel] = toDouble (
                directionFromAngles (speaker.azimuthDeg, speaker.elevationDeg));
        }

        for (int i = 0; i < layout.numChannels; ++i)
        {
            if (! geometryForLayout.active[(size_t) i])
                continue;
            for (int j = i + 1; j < layout.numChannels; ++j)
            {
                if (! geometryForLayout.active[(size_t) j])
                    continue;
                for (int k = j + 1; k < layout.numChannels; ++k)
                {
                    if (! geometryForLayout.active[(size_t) k])
                        continue;

                    const auto& p1 = directions[(size_t) i];
                    const auto& p2 = directions[(size_t) j];
                    const auto& p3 = directions[(size_t) k];
                    auto normal = cross (p2 - p1, p3 - p1);
                    const auto normalLength = length (normal);
                    if (normalLength < 1.0e-9)
                        continue;
                    normal = normal * (1.0 / normalLength);
                    auto planeOffset = dot (normal, p1);
                    if (planeOffset < 0.0)
                    {
                        normal = normal * -1.0;
                        planeOffset = -planeOffset;
                    }

                    // Horizon-plane facets have no plane offset; skip them.
                    if (planeOffset < 1.0e-5)
                        continue;

                    bool isFacet = true;
                    for (int m = 0; m < layout.numChannels; ++m)
                    {
                        if (m == i || m == j || m == k
                            || ! geometryForLayout.active[(size_t) m])
                            continue;
                        if (dot (normal, directions[(size_t) m]) > planeOffset + 1.0e-6)
                        {
                            isFacet = false;
                            break;
                        }
                    }
                    if (! isFacet)
                        continue;

                    const auto determinant = dot (p1, cross (p2, p3));
                    if (std::abs (determinant) < 1.0e-9)
                        continue;

                    Triangle triangle;
                    triangle.a = i;
                    triangle.b = j;
                    triangle.c = k;
                    const auto r0 = cross (p2, p3) * (1.0 / determinant);
                    const auto r1 = cross (p3, p1) * (1.0 / determinant);
                    const auto r2 = cross (p1, p2) * (1.0 / determinant);
                    triangle.row0 = { (float) r0.x, (float) r0.y, (float) r0.z };
                    triangle.row1 = { (float) r1.x, (float) r1.y, (float) r1.z };
                    triangle.row2 = { (float) r2.x, (float) r2.y, (float) r2.z };
                    geometryForLayout.triangles.push_back (triangle);
                }
            }
        }

        // Layouts with no height speakers have no spherical facets (all their
        // speakers lie on the horizon). Use true vector panning between the
        // two azimuth neighbours instead of the proximity fallback.
        if (geometryForLayout.triangles.empty())
        {
            for (int channel = 0; channel < layout.numChannels; ++channel)
            {
                if (! geometryForLayout.active[(size_t) channel])
                    continue;
                const auto speakerType = layout.speakerTypes[(size_t) channel];
                const auto azimuth = speakerTable[(size_t) speakerType].azimuthDeg;
                auto wrapped = std::fmod (azimuth + 360.0f, 360.0f);
                if (wrapped < 0.0f)
                    wrapped += 360.0f;
                geometryForLayout.azimuthOrder.emplace_back (wrapped, channel);
            }
            std::sort (geometryForLayout.azimuthOrder.begin(),
                       geometryForLayout.azimuthOrder.end());
        }
    }
}

std::array<float, kSpeakerCount> VBAP::planarGains (int layoutIndex,
                                                     float azimuthDeg) const noexcept
{
    const auto& geometryForLayout = geometry[(size_t) layoutIndex];
    const auto& order = geometryForLayout.azimuthOrder;
    std::array<float, kSpeakerCount> out {};
    const auto count = (int) order.size();
    if (count == 0)
    {
        const auto d = directionFromAngles (azimuthDeg, 0.0f);
        return fallbackGains (layoutIndex, d);
    }
    if (count == 1)
    {
        out[(size_t) order[0].second] = 1.0f;
        return out;
    }

    auto target = std::fmod (azimuthDeg + 360.0f, 360.0f);
    if (target < 0.0f)
        target += 360.0f;

    for (const auto& entry : order)
    {
        if (std::abs (entry.first - target) < 1.0e-3f)
        {
            out[(size_t) entry.second] = 1.0f;
            return out;
        }
    }

    int previous = count - 1;
    for (int i = 0; i < count; ++i)
    {
        if (order[(size_t) i].first <= target)
            previous = i;
    }
    const auto next = (previous + 1) % count;
    auto angle0 = order[(size_t) previous].first;
    auto angle1 = order[(size_t) next].first;
    if (angle1 <= angle0)
        angle1 += 360.0f;
    auto t = target;
    if (t < angle0)
        t += 360.0f;

    const auto rad0 = angle0 * kDegToRad;
    const auto rad1 = angle1 * kDegToRad;
    const auto radT = t * kDegToRad;
    const auto determinant = std::sin (rad0 - rad1);
    if (std::abs (determinant) < 1.0e-6f)
    {
        out[(size_t) order[(size_t) previous].second] = 1.0f;
        return out;
    }

    const auto dx = std::sin (radT);
    const auto dy = std::cos (radT);
    auto g0 = (dx * std::cos (rad1) - std::sin (rad1) * dy) / determinant;
    auto g1 = (std::sin (rad0) * dy - std::cos (rad0) * dx) / determinant;
    g0 = std::max (0.0f, g0);
    g1 = std::max (0.0f, g1);
    const auto energy = g0 * g0 + g1 * g1;
    if (energy < 1.0e-12f)
    {
        out[(size_t) order[(size_t) previous].second] = 1.0f;
        return out;
    }
    const auto inv = 1.0f / std::sqrt (energy);
    out[(size_t) order[(size_t) previous].second] = g0 * inv;
    out[(size_t) order[(size_t) next].second] = g1 * inv;
    return out;
}

std::array<float, kSpeakerCount> VBAP::fallbackGains (int layoutIndex,
                                                       const Vec3& direction) const noexcept
{
    std::array<float, kSpeakerCount> out {};
    const auto& layout = getLayoutTable()[(size_t) layoutIndex];
    const auto& speakerTable = getSpeakerTable();
    const auto& geometryForLayout = geometry[(size_t) layoutIndex];
    const auto& d = direction;
    double energy = 0.0;

    for (int channel = 0; channel < layout.numChannels; ++channel)
    {
        if (! geometryForLayout.active[(size_t) channel])
            continue;
        const auto speakerType = layout.speakerTypes[(size_t) channel];
        const auto& speaker = speakerTable[(size_t) speakerType];
        const auto s = directionFromAngles (speaker.azimuthDeg, speaker.elevationDeg);
        const auto c = (double) clampValue (d.x * s.x + d.y * s.y + d.z * s.z, 0.0f, 1.0f);
        const auto weight = std::pow (c, 6.0);
        out[(size_t) channel] = (float) weight;
        energy += (double) out[(size_t) channel] * out[(size_t) channel];
    }

    if (energy < 1.0e-12 && geometryForLayout.activeCount > 0)
    {
        const auto equal = 1.0f / std::sqrt ((float) geometryForLayout.activeCount);
        for (int channel = 0; channel < layout.numChannels; ++channel)
            if (geometryForLayout.active[(size_t) channel])
                out[(size_t) channel] = equal;
        return out;
    }

    const auto inv = 1.0 / std::sqrt (energy);
    for (auto& gain : out)
        gain = (float) ((double) gain * inv);
    return out;
}

std::array<float, kSpeakerCount> VBAP::computePointGains (OutputLayout layout,
                                                           float azimuthDeg,
                                                           float elevationDeg) const noexcept
{
    auto layoutIndex = (int) layout;
    if (layoutIndex <= 0 || layoutIndex >= kLayoutCount)
        layoutIndex = (int) OutputLayout::SevenOneFour;

    const auto& geometryForLayout = geometry[(size_t) layoutIndex];
    const auto& layoutInfo = getLayoutTable()[(size_t) layoutIndex];
    const auto d = directionFromAngles (azimuthDeg,
                                        clampValue (elevationDeg,
                                                    kMinElevation, kMaxElevation));

    if (geometryForLayout.triangles.empty())
        return planarGains (layoutIndex, azimuthDeg);

    float bestMin = -1.0f;
    float bg1 = 0.0f, bg2 = 0.0f, bg3 = 0.0f;
    int ba = -1, bb = -1, bc = -1;

    for (const auto& triangle : geometryForLayout.triangles)
    {
        const auto g1 = triangle.row0.x * d.x + triangle.row0.y * d.y + triangle.row0.z * d.z;
        const auto g2 = triangle.row1.x * d.x + triangle.row1.y * d.y + triangle.row1.z * d.z;
        const auto g3 = triangle.row2.x * d.x + triangle.row2.y * d.y + triangle.row2.z * d.z;
        const auto mn = std::min (g1, std::min (g2, g3));
        if (mn > bestMin)
        {
            bestMin = mn;
            bg1 = g1;
            bg2 = g2;
            bg3 = g3;
            ba = triangle.a;
            bb = triangle.b;
            bc = triangle.c;
        }
    }

    // Directions outside the convex hull (common for layouts without full
    // height coverage, or legacy 5.1/7.1) are spread to nearby speakers.
    if (ba < 0 || bestMin < -1.0e-4f)
        return fallbackGains (layoutIndex, d);

    std::array<float, kSpeakerCount> out {};
    out[(size_t) ba] = std::max (0.0f, bg1);
    out[(size_t) bb] = std::max (0.0f, bg2);
    out[(size_t) bc] = std::max (0.0f, bg3);

    float energy = 0.0f;
    for (int channel = 0; channel < layoutInfo.numChannels; ++channel)
        energy += out[(size_t) channel] * out[(size_t) channel];
    if (energy < 1.0e-12f)
        return fallbackGains (layoutIndex, d);

    const auto inv = 1.0f / std::sqrt (energy);
    for (int channel = 0; channel < layoutInfo.numChannels; ++channel)
        out[(size_t) channel] *= inv;
    return out;
}

std::array<float, kSpeakerCount> VBAP::computePointGains (float azimuthDeg,
                                                           float elevationDeg) const noexcept
{
    return computePointGains (OutputLayout::SevenOneFour, azimuthDeg, elevationDeg);
}

std::array<float, kSpeakerCount> VBAP::computeGains (OutputLayout layout,
                                                      float azimuthDeg,
                                                      float elevationDeg,
                                                      float size01) const noexcept
{
    auto layoutIndex = (int) layout;
    if (layoutIndex <= 0 || layoutIndex >= kLayoutCount)
        layoutIndex = (int) OutputLayout::SevenOneFour;
    const auto actualLayout = (OutputLayout) layoutIndex;
    const auto& layoutInfo = getLayoutTable()[(size_t) layoutIndex];
    const auto& geometryForLayout = geometry[(size_t) layoutIndex];

    const auto size = clamp01 (size01);
    if (size < 1.0e-5f)
        return computePointGains (actualLayout, azimuthDeg, elevationDeg);

    // Spread the object across a neighbourhood of directions, combining those
    // panners by energy. This keeps the centre of gravity on the requested
    // point while widening the object smoothly.
    const auto spreadAz = 62.0f * size;
    const auto spreadEl = 35.0f * size;
    const auto el = clampValue (elevationDeg, kMinElevation, kMaxElevation);
    const auto az = wrapAzimuth (azimuthDeg);

    struct Tap { float az, el, weight; };
    const Tap taps[] = {
        { az,            el,  0.40f },
        { az - spreadAz, el,  0.15f },
        { az + spreadAz, el,  0.15f },
        { az, clampValue (el + spreadEl, kMinElevation, kMaxElevation), 0.15f },
        { az, clampValue (el - spreadEl, kMinElevation, kMaxElevation), 0.15f }
    };

    std::array<float, kSpeakerCount> energy {};
    for (const auto& tap : taps)
    {
        const auto g = computePointGains (actualLayout, tap.az, tap.el);
        for (int channel = 0; channel < layoutInfo.numChannels; ++channel)
            energy[(size_t) channel] += tap.weight * g[(size_t) channel] * g[(size_t) channel];
    }

    // A little of the size goes into an all-round, fully decorrelated bed.
    const auto diffuse = 0.10f * size * size;
    const auto spatialCount = std::max (1, geometryForLayout.activeCount);
    for (int channel = 0; channel < layoutInfo.numChannels; ++channel)
    {
        if (geometryForLayout.active[(size_t) channel])
            energy[(size_t) channel] = (1.0f - diffuse) * energy[(size_t) channel]
                                     + diffuse / (float) spatialCount;
    }

    float total = 0.0f;
    for (const auto value : energy)
        total += value;
    if (total < 1.0e-12f)
        return computePointGains (actualLayout, azimuthDeg, elevationDeg);

    std::array<float, kSpeakerCount> gains {};
    const auto inv = 1.0f / std::sqrt (total);
    for (int channel = 0; channel < layoutInfo.numChannels; ++channel)
        gains[(size_t) channel] = std::sqrt (std::max (0.0f, energy[(size_t) channel])) * inv;
    return gains;
}

std::array<float, kSpeakerCount> VBAP::computeGains (float azimuthDeg,
                                                      float elevationDeg,
                                                      float size01) const noexcept
{
    return computeGains (OutputLayout::SevenOneFour, azimuthDeg, elevationDeg, size01);
}

} // namespace atmos
