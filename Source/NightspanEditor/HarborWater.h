#pragma once

#include "CoreMinimal.h"
#include "../Nightspan/Drive/NSMath.h"

inline constexpr int HarborWaterSize = 512;
inline constexpr float HarborFlowSpan = 4096.f;
inline constexpr night::V2 HarborFlowOrigin{.5f, .25f};

inline FColor harborWave(int x, int y) {
    using night::V2;
    const V2 uv = V2{x + .5f, y + .5f} / float(HarborWaterSize);
    // Integer wave vectors close exactly at the tile edges. The wind pushes
    // mostly across the channel, with broader spreading in the short chop.
    constexpr V2 modes[] = {
        {6,2}, {8,-1}, {9,4}, {11,2}, {12,-4}, {13,1}, {15,6}, {16,-2},
        {17,4}, {19,-7}, {20,-1}, {21,9}, {23,2}, {26,-5}, {27,7}, {29,-12},
        {31,4}, {34,13}, {36,-6}, {38,1}, {41,-19}, {43,16}, {47,-8}, {50,4},
        {53,21}, {55,-29}, {59,9}, {61,-17}, {64,35}, {69,-3}, {72,-34}, {77,19}
    };
    V2 slope{};
    float height = 0;
    night::Rng rng{814};
    for (const V2 k : modes) {
        const float phase = night::Tau * (night::dot(k, uv) + rng.value());
        const float frequency = night::len(k);
        const float weight = 1.f / (1.f + .014f * frequency);
        height += weight * std::sin(phase) / frequency;
        slope += k * (weight * std::cos(phase) / frequency);
    }
    // A nonlinear height profile steepens the shoulders of high crests
    // while preserving the tangent direction of the analytic derivative.
    const V2 tilt = slope * (-.085f * (1.f + night::clamp(height, -.55f, .55f)));
    const night::V3 n = night::unit(night::V3{tilt, 1.f});
    const auto encode = [](float value) { return uint8(128.f + 127.5f * value); };
    return FColor(encode(n.x), encode(n.y), encode(n.z), 255);
}

inline FColor harborFlow(int x, int y) {
    using night::V2;
    // One bounded chart centered on the two passages around Breakwater.
    // Fade to open water before the clamped outer rim beyond the harbor.
    const V2 uv = V2{x + .5f, y + .5f} / float(HarborWaterSize);
    const V2 p = (uv - HarborFlowOrigin) * HarborFlowSpan;
    const float edge = night::smooth(0.f, .08f, std::min({uv.x, uv.y, 1.f-uv.x, 1.f-uv.y}));
    const auto bell = [](float t) { return std::exp(-t*t); };
    const auto eddy = [&](V2 center, float radius, float strength) {
        const V2 d = (p - center) / radius;
        return night::right(d) * (strength * std::exp(-night::len2(d)));
    };
    // Flood tide accelerates through the narrows. Return eddies turn
    // opposite ways in the shelter of West Quay and the eastern gate.
    const float narrows = bell((p.y - 1330.f) / 620.f);
    const float jets = bell((p.x + 585.f) / 130.f) + bell((p.x - 555.f) / 108.f);
    const float shear = std::sin(.037f*p.x + .018f*p.y + 1.1f*std::sin(.023f*p.y));
    const float streaks = std::sin(.013f*p.x - .061f*p.y + 1.7f*shear);
    V2 velocity{.035f*streaks, -.055f - .26f*jets*narrows + .04f*shear};
    velocity += eddy({-644,867}, 112.f, .48f) + eddy({628,805}, 142.f, -.51f);
    velocity += eddy({-344,688}, 258.f, -.34f) + eddy({297,721}, 196.f, .39f);
    velocity += eddy({-548,1813}, 160.f, -.39f) + eddy({567,1706}, 122.f, .36f);
    velocity += eddy({-549,-258}, 177.f, .27f) + eddy({563,-363}, 154.f, -.25f);
    velocity *= edge;
    // RG encodes signed m/s in [-.5,.5]. B controls surface agitation,
    // A staggers advection resets so the basin never pulses in unison.
    const float chop = .38f + edge * (.18f*streaks + .12f*shear) + .91f*night::len(velocity);
    const float phase = .5f + edge * (.26f*shear - .23f*streaks);
    const auto pack = [](float value) { return uint8(night::sat(value) * 255.f + .5f); };
    return FColor(pack(.5f + velocity.x), pack(.5f + velocity.y), pack(chop), pack(phase));
}
