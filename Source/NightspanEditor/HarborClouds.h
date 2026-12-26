#pragma once

#include "CoreMinimal.h"
#include "../Nightspan/Drive/NSMath.h"

// Linear masks at texel centers. Wrap the lattice too, so warped samples
// crossing a tile boundary see the same neighbors on both sides.
inline FColor harborCloud(int x, int y) {
    using night::V2;
    const V2 uv{((x & 1023) + .5f) / 1024.f, ((y & 1023) + .5f) / 1024.f};
    const auto cell = [](int i, int j, int width, int height, uint32 seed) {
        const auto column = uint32((i + width) % width);
        const auto row = uint32((j + height) % height);
        return night::mixBits(column * 0x9e3779b9u + row * 0x85ebca6bu + seed);
    };
    const auto noise = [&](V2 p, int width, int height, uint32 seed) {
        const float u = p.x * width, v = p.y * height;
        const int i = int(std::floor(u)), j = int(std::floor(v));
        const float a = u - i, b = v - j;
        const auto corner = [&](int dx, int dy) {
            constexpr float d = .70710678f;
            constexpr V2 gradients[] = {{1,0}, {-1,0}, {0,1}, {0,-1}, {d,d}, {-d,d}, {d,-d}, {-d,-d}};
            return night::dot(gradients[cell(i + dx, j + dy, width, height, seed) & 7u], {a - dx, b - dy});
        };
        const float t = night::smooth(0, 1, a);
        return night::lerp(night::lerp(corner(0, 0), corner(1, 0), t),
                           night::lerp(corner(0, 1), corner(1, 1), t), night::smooth(0, 1, b));
    };
    const auto billows = [&](int scale, float warp, float bias, uint32 seed) {
        const auto offset = [&](int n) {
            return V2{noise(uv, n, n, seed), noise(uv, n, n, seed + 1)};
        };
        const V2 p = uv + (offset(scale - 2) + offset(scale * 3) * .25f) * (warp / scale);
        const V2 grid = p * float(scale);
        const int i = int(std::floor(grid.x)), j = int(std::floor(grid.y));
        float nearest = 1.f;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const uint32 bits = cell(i + dx, j + dy, scale, scale, seed + 2);
                const V2 jitter{float(bits & 65535u), float(bits >> 16)};
                const V2 center = V2{i + dx + .1f, j + dy + .1f} + jitter * (.8f / 65535.f);
                nearest = std::min(nearest, night::len2(grid - center));
            }
        }
        // Round tops, scalloped edges and a broader field that joins adjacent cells into banks.
        float density = bias + (.18f - nearest) * .82f + noise(p, scale - 4, scale - 4, seed + 3) * .63f;
        V2 detail = p;
        float weight = .45f;
        for (int n = scale * 2; n <= 320; n *= 2) {
            density += weight * noise(detail, n, n, seed + uint32(n));
            detail = night::lerp(detail, uv, .5f);
            weight *= .63f;
        }
        return density;
    };

    // Stretch along the wind and bend entire groups of fibers together. They fray out of a few tufts, with clear sky between.
    const float bend = .11f * noise(uv, 3, 4, 101) + .05f * noise(uv, 7, 9, 102)
                     + .008f * noise(uv, 24, 30, 107);
    const V2 wind{uv.x, uv.y + bend};
    const float tuft = night::smooth(-.12f, .42f, noise(wind, 4, 7, 103) + .5f * noise(wind, 9, 17, 108));
    const float cirrus = tuft * (.42f + .55f * noise(wind, 6, 27, 104) + .42f * noise(wind, 13, 71, 105)
                       + .30f * noise(wind, 31, 163, 106));
    const auto pack = [](float value) { return uint8(night::sat(value) * 255.f + .5f); };
    return FColor(pack(billows(9, .58f, .53f, 11)), pack(billows(21, 1.25f, .51f, 47)), pack(cirrus), 255);
}
