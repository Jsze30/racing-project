#include "NSMesh.h"

namespace night {
namespace {

// The smoked sockets stay on the body. Raise each active core just above its
// lens and return the tinted bevel to the perimeter in attachments.md.
void optic(Geo g, float x, V2 start, V2 end, float width, Mat core) {
    const V3 normal{x < 0 ? -1.f : 1.f, 0, 0};
    const V3 a{x, start.x, start.y}, b{x, end.x, end.y};
    const V3 along = unit(b - a);
    const V3 across = cross(normal, along);
    const auto outline = [&](float inset, float depth) {
        const V3 u = along * (.21f * width);
        const V3 w = across * (.5f * width - inset);
        const V3 p = a + normal * depth + along * inset;
        const V3 q = b + normal * depth - along * inset;
        return std::array{p - .58f*w, p + u - w, q - u - w, q - .58f*w,
                          q + .58f*w, q - u + w, p + u + w, p + .58f*w};
    };
    const auto rim = outline(0, .001f);
    const auto face = outline(width * .095f, .004f);
    const Mat edge = lit(core.color, core.glow * .32f);
    for (std::size_t i = 0; i < face.size(); ++i) {
        const std::size_t j = (i + 1) % face.size();
        g.quad(rim[i], rim[j], face[j], face[i], edge);
    }
    g.quad(face[0], face[1], face[6], face[7], core);
    g.quad(face[1], face[2], face[5], face[6], core);
    g.quad(face[2], face[3], face[4], face[5], core);
}

void activeLamps(Geo g, const Vehicle& v) {
    constexpr Mat brake = lit(0xff1a0c, 12);
    constexpr Mat reverse = lit(0xfff6e8, 6);
    constexpr Mat head = lit(0xfff6ea, 10);
    const auto pair = [&](float x, V2 a, V2 b, float width, Mat m) {
        optic(g, x, a, b, width, m);
        optic(g, x, {-a.x, a.y}, {-b.x, b.y}, width, m);
    };
    const bool backing = v.gear == -1;
    switch (v.model) {
    case Model::Kestrel:
        if (v.braking) pair(-2.290f, {.455f,.634f}, {.860f,.634f}, .032f, brake);
        if (backing) pair(-2.290f, {.306f,.634f}, {.401f,.634f}, .026f, reverse);
        break;
    case Model::Alba:
        if (v.braking) pair(-2.420f, {.525f,.719f}, {.843f,.719f}, .033f, brake);
        if (backing) pair(-2.420f, {.365f,.719f}, {.472f,.719f}, .025f, reverse);
        break;
    case Model::Vesper:
        if (v.braking) pair(-2.176f, {.826f,.470f}, {.685f,.755f}, .032f, brake);
        if (backing) pair(-2.176f, {.508f,.485f}, {.608f,.485f}, .025f, reverse);
        break;
    case Model::Halcyon:
        if (v.braking) pair(-2.245f, {.778f,.515f}, {.778f,.707f}, .040f, brake);
        if (backing) pair(-2.245f, {.670f,.515f}, {.670f,.601f}, .026f, reverse);
        break;
    case Model::Kite:
        if (v.braking) pair(-1.039f, {.014f,.871f}, {.089f,.934f}, .021f, brake);
        pair(.884f, {.064f,.773f}, {.164f,.822f}, .031f, head);
        break;
    case Model::Wraith:
        if (v.braking) optic(g, -1.065f, {-.066f,.773f}, {.066f,.773f}, .026f, brake);
        optic(g, .935f, {-.052f,.783f}, {.052f,.783f}, .040f, head);
        pair(.935f, {.084f,.747f}, {.106f,.827f}, .019f, lit(0x52dce8, 4));
        break;
    }
}

// Blade-local X points into the airflow, Y runs along the hinge.
// The tip sections shorten at both ends while the center spans the full tray.
void aerofoil(Geo blade, float halfSpan, float chord, float height, Mat skin, Mat trim) {
    constexpr Mat carbon{0x182029, .29f, .31f};
    const auto profile = [&](float station) {
        const float y = station * halfSpan;
        const float tip = std::abs(station) == 1.f ? 1.f : 0.f;
        const float nose = -.12f * tip * chord;
        const float tail = (-1.f + .18f * tip) * chord;
        const float h = height * (1.f - .35f * tip);
        return std::array<V3, 6>{{
            {nose,y,0}, {nose - .10f*chord,y,h}, {-.46f*chord,y,h},
            {tail,y,.31f*h}, {tail,y,-.25f*h}, {-.32f*chord,y,-h}
        }};
    };
    auto previous = profile(-1);
    for (std::size_t i = 1; i + 1 < previous.size(); ++i)
        blade.tri(previous[0], previous[i], previous[i+1], trim);
    for (float station : {-.78f, .78f, 1.f}) {
        const auto next = profile(station);
        for (std::size_t i = 0; i < next.size(); ++i) {
            const std::size_t j = (i + 1) % next.size();
            const Mat m = i == 3 ? trim : (i >= 4 || i == 0 ? carbon : skin);
            blade.quad(previous[i], next[i], next[j], previous[j], m);
        }
        previous = next;
    }
    for (std::size_t i = 1; i + 1 < previous.size(); ++i)
        blade.tri(previous[0], previous[i+1], previous[i], trim);
}

void hingeBearing(Geo base, float station) {
    constexpr Mat graphite = steel(0x414951);
    base.box({-.006f,station,-.020f}, {.018f,.048f,.024f}, graphite);
    base.tube({0,station-.035f,0}, {0,station+.035f,0}, .011f, graphite, 8);
}

void actuator(Geo base, Frame hinge, float chord, float station) {
    const V3 foot{-.82f * chord, station, -.027f};
    const V3 pin = hinge.point({-.32f * chord, station, -.020f});
    const V3 collar = foot + unit(pin - foot) * (.42f * chord);
    base.tube(foot, collar, .0075f, steel(0x505966), 6);
    base.tube(collar, pin, .0045f, steel(0xbac4c9, .19f), 6, false);
    base.tube(foot - V3{0,.016f,0}, foot + V3{0,.016f,0}, .010f, steel(0x323941), 6);
    base.tube(pin - V3{0,.014f,0}, pin + V3{0,.014f,0}, .009f, steel(0x5d6874), 6);
}

void airbrake(Geo g, const Spec& s, float deployment) {
    const Geo base = g.local({-1.780f,0,.805f});
    const Frame hinge = pose({}, 0, -radians(55) * deployment);
    aerofoil(base.local(hinge), .660f, .365f, .015f, lacquer(s.color), steel(0xb88a52));
    for (float side : {-1.f, 1.f}) {
        hingeBearing(base, .432f * side);
        actuator(base, hinge, .365f, .342f * side);
    }
}

void stabilizers(Geo g, const Spec& s, float deployment) {
    const Frame hinge = pose({}, 0, -radians(65) * deployment);
    for (float side : {-1.f, 1.f}) {
        const Geo base = g.local({-1.805f,.630f*side,.830f}, -side * Pi * .5f);
        aerofoil(base.local(hinge), .325f, .270f, .014f, lacquer(s.color), steel(0xce8459));
        hingeBearing(base, -.192f);
        hingeBearing(base, .192f);
        actuator(base, hinge, .270f, 0);
    }
}

// Sweep a U-shaped casting over the disc. The inner channel stays open for
// the rotor, with the pad faces inset on either side of its swept track.
void caliper(Geo hub, float offset, float radius, bool front, bool bike, Mat finish) {
    Geo jaw = hub.local({0,offset,0}, 0, radians(front ? 160.f : 21.f));
    const float span = front ? .48f : .39f;
    const float width = bike ? .018f : .032f;
    const float slot = bike ? .005f : .016f;
    const float depth = bike ? .033f : .048f;
    const auto section = [&](float station) {
        const V2 d = dir(span * station);
        const auto p = [&](float r, float y) { return V3{r * d.x, y, r * d.y}; };
        const float end = std::abs(station) == 1.f ? 1.f : 0.f;
        const float inner = radius - depth + .012f * end;
        const float outer = radius + .019f - .004f * end;
        return std::array{
            p(inner, -width), p(outer - .005f, -width), p(outer, -width + .005f),
            p(outer, width - .005f), p(outer - .005f, width), p(inner, width),
            p(inner, slot), p(radius + .006f, slot), p(radius + .006f, -slot), p(inner, -slot)
        };
    };
    const auto closeEnd = [&](const auto& p, bool first) {
        const auto cap = [&](int a, int b, int c, int d) {
            if (first) jaw.quad(p[d], p[c], p[b], p[a], finish);
            else jaw.quad(p[a], p[b], p[c], p[d], finish);
        };
        cap(0, 1, 8, 9);
        cap(1, 2, 3, 8);
        cap(3, 4, 7, 8);
        cap(4, 5, 6, 7);
    };
    auto last = section(-1);
    closeEnd(last, true);
    for (float t : {-.5f, 0.f, .5f, 1.f}) {
        const auto next = section(t);
        for (std::size_t i = 0; i < last.size(); ++i) {
            const std::size_t j = (i + 1) % last.size();
            const Mat m = i >= 6 && i <= 8 ? steel(0x302e2c, .65f) : finish;
            jaw.quad(last[i], last[j], next[j], next[i], m);
        }
        last = next;
    }
    closeEnd(last, false);

    const V3 axis{0, offset > 0 ? 1.f : -1.f, 0};
    for (float angle : {-.70f * span, .70f * span}) {
        const V2 d = dir(angle) * (radius - depth * .29f);
        const V3 boss = V3{d.x,0,d.y} + width * axis;
        jaw.cone(boss - .001f*axis, boss + .004f*axis, .009f, .006f, steel(0xc4bdad), 6);
    }
    // Angled cooling slots between the two outboard bolt heads.
    for (float angle : {-.25f * span, 0.f, .25f * span}) {
        Geo face = jaw.local(axis * (width + .0008f), 0, angle);
        const V3 a{radius - .70f*depth, 0, -.008f};
        const V3 b{radius + .003f, 0, .002f};
        const V3 edge = axis.y * .006f * Up;
        face.quad(a, a + edge, b + edge, b, steel(0x252731, .54f));
    }
}

void uprights(Geo g, const Vehicle& v, const Spec& s) {
    constexpr std::array<RGB, ModelCount> enamel{
        0xf2ae2b, 0x477b95, 0xe66832, 0xd28655, 0xbc8646, 0x686c73
    };
    const Mat finish{enamel[static_cast<std::size_t>(s.model)], .32f, .46f};
    // Use the wheel builder's exact steering and suspension pose in body
    // coordinates, with no rotation of the casting around the axle.
    Vehicle local{.model = s.model, .steerAngle = v.steerAngle, .wheels = v.wheels};
    for (int i = 0; i < 4; i += s.bike ? 2 : 1) {
        local.wheels[i].spin = 0;
        const Geo hub = g.local(wheelFrame(local, i));
        const bool front = i < 2;
        const float radius = front ? s.frontRadius : s.rearRadius;
        if (s.model == Model::Kite) {
            if (front) {
                for (float side : {-1.f, 1.f})
                    caliper(hub, side * .052f, .155f, front, s.bike, finish);
            } else {
                caliper(hub, .066f, .115f, front, s.bike, finish);
            }
        } else if (s.model == Model::Wraith) {
            caliper(hub, front ? -.056f : .067f, radius * .62f, front, s.bike, finish);
        } else {
            caliper(hub, i % 2 ? .030f : -.030f, radius * .56f, front, s.bike, finish);
        }
    }
}

} // namespace

void movingParts(Geo g, const Vehicle& v, double) {
    const Spec& s = spec(v.model);
    if (s.model == Model::Vesper) airbrake(g, s, sat(v.aero));
    if (s.model == Model::Halcyon) stabilizers(g, s, sat(v.aero));
    activeLamps(g, v);
    uprights(g, v, s);
}

} // namespace night
