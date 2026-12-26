#pragma once

#include "../Nightspan/Drive/NSMath.h"

// What years of traffic leave on asphalt, for one tile of 128 by 12.8 m: 4 paving lanes of 3.2 m side by side,
// each one running along the tile. The stones of the photographed asphalt are gone after a few meters, these marks stay.
// R: tar poured over cracks and joints. G: open cracks. B: stains, .5 is clean. A: repairs, .5 is the old road,
// less is fresh and dark, more is bleached.
constexpr int RoadWearWidth = 4096, RoadWearHeight = 1024;
inline std::vector<std::uint8_t> roadWear() {
    using night::V2;
    constexpr int width = RoadWearWidth, height = RoadWearHeight;
    constexpr float length = 128, lane = 3.2f, across = 4 * lane;
    constexpr float stepX = length / width, stepY = across / height;
    const auto cell = [](int i, int j, int n, int m, std::uint32_t seed) {
        return night::mixBits(std::uint32_t((i % n + n) % n) * 0x9e3779b9u + std::uint32_t((j % m + m) % m) * 0x85ebca6bu + seed);
    };
    // Smooth value noise with n by m knots on the tile, from 0 to 1.
    const auto noise = [&](V2 at, int n, int m, std::uint32_t seed) {
        const float x = at.x / length * n, y = at.y / across * m;
        const int i = int(std::floor(x)), j = int(std::floor(y));
        const auto knot = [&](int dx, int dy) { return float(cell(i + dx, j + dy, n, m, seed) >> 8) / 16777215.f; };
        const float t = night::smooth(0, 1, x - i);
        return night::lerp(night::lerp(knot(0, 0), knot(1, 0), t), night::lerp(knot(0, 1), knot(1, 1), t), night::smooth(0, 1, y - j));
    };
    std::vector<float> tar(width * height), crack(width * height), stain(width * height), repair(width * height, .5f);
    // A line with soft edges. The tile goes on past its ends. A row keeps it inside its own paving lane.
    const auto line = [&](std::vector<float>& image, V2 a, V2 b, float half, float strength, int row) {
        const float low = std::max(std::min(a.y, b.y) - half - stepY, row < 0 ? -1e9f : row * lane);
        const float high = std::min(std::max(a.y, b.y) + half + stepY, row < 0 ? 1e9f : (row + 1) * lane);
        const int x0 = int(std::floor((std::min(a.x, b.x) - half) / stepX)) - 1, x1 = int(std::ceil((std::max(a.x, b.x) + half) / stepX)) + 1;
        for (int y = int(std::ceil(low / stepY - .5f)); (y + .5f) * stepY < high; ++y) for (int x = x0; x <= x1; ++x) {
            const V2 p{(x + .5f) * stepX, (y + .5f) * stepY}, d = b - a;
            const float t = night::sat(night::dot(p - a, d) / std::max(1e-6f, night::len2(d)));
            const V2 off = p - a - d * t;
            // Texels are longer than wide, so the soft edge is measured in texels.
            const float reach = night::len(off), rim = stepY + (stepX - stepY) * std::abs(off.x) / std::max(1e-5f, reach);
            const float cover = strength * night::sat((half - reach) / rim + .5f);
            float& texel = image[std::size_t(((y % height) + height) % height * width + ((x % width) + width) % width)];
            texel = std::max(texel, cover);
        }
    };
    night::Rng rng{night::mixBits(17)};
    // A crack that wanders. Its branches are thinner and shorter.
    const auto wander = [&](auto& self, std::vector<float>& image, V2 p, float angle, float run, float half, float strength, int row, int depth) -> void {
        const float aim = angle, step = .13f;
        for (float done = 0; done < run; done += step) {
            angle += rng.range(-.8f, .8f) + .5f * (aim - angle);
            const V2 q = p + night::dir(angle) * step;
            line(image, p, q, half * rng.range(.45f, 1.3f), strength, row);
            if (depth && rng.value() < .035f)
                self(self, image, q, angle + (rng.index(2) ? .9f : -.9f) + rng.range(-.3f, .3f), run * rng.range(.12f, .35f), half * .75f, strength, row, depth - 1);
            p = q;
        }
    };
    // Rows differ: the outer lane has carried trucks for years, the inner ones less, the last one is the quiet edge.
    const int sealed[] = {10, 7, 4, 6}, cuts[] = {9, 6, 2, 4};
    for (int row = 0; row < 4; ++row) {
        const float base = row * lane;
        // The joint between two passes of the paver, sealed for some lengths and left open for others.
        for (float x = 0; x < length;) {
            const float run = rng.range(5, 19), y = base + .03f;
            if (rng.value() < .55f) wander(wander, tar, {x, y}, 0, run * .8f, rng.range(.018f, .034f), .9f, -1, 0);
            else line(crack, {x, y}, {x + run * .9f, y}, .012f, .55f, -1);
            x += run;
        }
        for (int i = 0; i < sealed[row]; ++i) {
            const V2 p{(i + rng.value()) * length / sealed[row], base};
            if (rng.value() < .62f) wander(wander, tar, p, 1.57f + rng.range(-.16f, .16f), lane * rng.range(.75f, 1.1f), rng.range(.019f, .034f), 1, row, 1);
            else wander(wander, tar, {p.x, base + rng.range(.5f, 2.7f)}, rng.range(-.06f, .06f), rng.range(4, 13), rng.range(.017f, .03f), 1, row, 2);
        }
        // Trenches and patches, with sawn edges that were sealed when they were filled.
        for (int i = 0; i < cuts[row]; ++i) {
            const float x = (i + rng.range(.15f, .85f)) * length / cuts[row];
            const int kind = rng.index(3);
            const V2 half = kind == 0 ? V2{rng.range(.3f, .55f), lane * .5f} : kind == 1 ? V2{rng.range(2.5f, 7), rng.range(.28f, .5f)}
                                                                                     : V2{rng.range(.8f, 2.4f), rng.range(.6f, 1.2f)};
            const V2 c{x, base + (kind == 0 ? lane * .5f : rng.range(half.y + .1f, lane - half.y - .1f))};
            const float tone = rng.value() < .7f ? rng.range(.12f, .3f) : rng.range(.68f, .82f), skew = rng.range(-.05f, .05f);
            for (int y = int((c.y - half.y) / stepY); y < int((c.y + half.y) / stepY); ++y)
                for (int k = int((c.x - half.x) / stepX); k < int((c.x + half.x) / stepX); ++k) {
                    const int at = k + int(skew * (y * stepY - c.y) / stepX);
                    repair[std::size_t(y * width + (at % width + width) % width)] = tone;
                }
            const V2 u{half.x, 0}, v{skew * half.y, half.y};
            const float seal = rng.value() < .75f ? rng.range(.014f, .026f) : 0;
            if (seal > 0) for (auto [a, b] : {std::pair{c - u - v, c + u - v}, {c + u - v, c + u + v}, {c + u + v, c - u + v}, {c - u + v, c - u - v}})
                line(tar, a, b, seal, .85f, row);
        }
    }
    // Open cracks go where they like, and where the ground gives way they close into a net.
    for (int i = 0; i < 95; ++i)
        wander(wander, crack, {rng.range(0, length), rng.range(0, across)}, rng.range(0, night::Tau), rng.range(.8f, 4.5f), .011f, rng.range(.35f, .85f), -1, 2);
    constexpr int netX = 640, netY = 64; // Plates of 20 cm.
    std::vector<std::uint8_t> texels(std::size_t(width * height * 4));
    for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
        const std::size_t i = std::size_t(y * width + x);
        const V2 at{(x + .5f) * stepX, (y + .5f) * stepY};
        const float weak = night::smooth(.70f, .84f, .55f * noise(at, 26, 5, 31) + .45f * noise(at, 110, 14, 32));
        if (weak > 0) {
            const V2 warped = at + V2{noise(at, 900, 90, 33) - .5f, noise(at, 900, 90, 34) - .5f} * .10f;
            const float px = warped.x / length * netX, py = warped.y / across * netY;
            const int ci = int(std::floor(px)), cj = int(std::floor(py));
            float first = 9, second = 9;
            for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
                const std::uint32_t bits = cell(ci + dx, cj + dy, netX, netY, 35);
                const V2 center{ci + dx + float(bits & 65535u) / 65535, cj + dy + float(bits >> 16) / 65535};
                const float d = night::len(V2{px, py} - center);
                if (d < first) { second = first; first = d; } else second = std::min(second, d);
            }
            crack[i] = std::max(crack[i], weak * .75f * night::sat(1 - (second - first) * .20f / .02f));
        }
        // Clouds of dirt, streaks that tires and rain have drawn along the road, and drops of oil.
        const float cloud = .42f * noise(at, 32, 4, 41) + .3f * noise(at, 85, 9, 42) + .28f * noise(at, 256, 26, 43);
        const float streak = .55f * noise(at, 24, 40, 44) + .45f * noise(at, 60, 96, 45);
        float tone = .5f + .62f * (cloud - .5f) + .42f * (streak - .5f);
        const float px = at.x / length * 512, py = at.y / across * 52;
        const int ci = int(std::floor(px)), cj = int(std::floor(py));
        const float fray = .26f * (noise(at, 1500, 150, 47) - .5f);
        for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
            const std::uint32_t bits = cell(ci + dx, cj + dy, 512, 52, 46);
            if (bits % 100 > 16) continue;
            const V2 center{ci + dx + float(bits >> 8 & 1023u) / 1023, cj + dy + float(bits >> 18 & 1023u) / 1023};
            const float radius = .1f + .34f * float(bits >> 28) / 15;
            tone -= .30f * night::smooth(radius * 1.15f, radius * .1f, night::len(V2{px, py} - center) + fray);
        }
        const auto byte = [](float v) { return std::uint8_t(255 * night::sat(v) + .5f); };
        texels[4 * i] = byte(tar[i]);
        texels[4 * i + 1] = byte(crack[i]);
        texels[4 * i + 2] = byte(tone);
        texels[4 * i + 3] = byte(repair[i]);
    }
    return texels;
}
