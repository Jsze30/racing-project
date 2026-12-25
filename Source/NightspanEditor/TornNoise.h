#pragma once

#include "../Nightspan/Drive/NSMath.h"

// What eats into the edges of smoke, flames and white water: round billows with finer ones on them,
// at the texel centers of one tile. Every value from 0 to 1 covers the same share of it, so a
// threshold always takes away the share it names.
constexpr int TornNoiseSize = 512;
inline std::vector<std::uint8_t> tornNoise() {
    using night::V2;
    constexpr int size = TornNoiseSize;
    const auto cell = [](int i, int j, int n, std::uint32_t seed) {
        return night::mixBits(std::uint32_t((i + n) % n) * 0x9e3779b9u + std::uint32_t((j + n) % n) * 0x85ebca6bu + seed);
    };
    const auto swirl = [&](V2 uv, int n, std::uint32_t seed) {
        const V2 p = uv * float(n);
        const int i = int(std::floor(p.x)), j = int(std::floor(p.y));
        const float a = p.x - i, b = p.y - j;
        const auto corner = [&](int dx, int dy) {
            return night::dot(night::dir(night::Tau * float(cell(i + dx, j + dy, n, seed) & 1023u) / 1024), {a - dx, b - dy});
        };
        const float t = night::smooth(0, 1, a);
        return night::lerp(night::lerp(corner(0, 0), corner(1, 0), t), night::lerp(corner(0, 1), corner(1, 1), t), night::smooth(0, 1, b));
    };
    const auto lump = [&](V2 uv, int n, std::uint32_t seed) {
        const V2 p = uv * float(n);
        const int i = int(std::floor(p.x)), j = int(std::floor(p.y));
        float nearest = 1;
        for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
            const std::uint32_t bits = cell(i + dx, j + dy, n, seed);
            const V2 center{i + dx + float(bits & 65535u) / 65535, j + dy + float(bits >> 16) / 65535};
            nearest = std::min(nearest, night::len2(p - center));
        }
        return nearest;
    };
    std::vector<float> field(size * size);
    for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) {
        const V2 at{(x + .5f) / size, (y + .5f) / size};
        const V2 uv = at + V2{swirl(at, 5, 11), swirl(at, 5, 12)} * .09f + V2{swirl(at, 13, 13), swirl(at, 13, 14)} * .025f;
        float sum = 0, weight = 1;
        for (int n = 5; n <= 80; n *= 2) {
            sum += weight * (lump(uv, n, std::uint32_t(n)) + .55f * swirl(uv, n, std::uint32_t(n) + 1));
            weight *= .56f;
        }
        field[std::size_t(y * size + x)] = sum;
    }
    std::vector<float> order = field;
    std::sort(order.begin(), order.end());
    std::vector<std::uint8_t> texels(field.size());
    for (std::size_t i = 0; i < field.size(); ++i)
        texels[i] = std::uint8_t(255 * (std::lower_bound(order.begin(), order.end(), field[i]) - order.begin()) / std::ptrdiff_t(order.size()));
    return texels;
}
