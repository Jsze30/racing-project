#include "NSCoachwork.h"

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
    const auto rim = outline(0, x < 0 ? -.002f : .001f);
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

// Sweep a red prism over the running lens. Miter the cross sections so a
// continuous filament follows the elbow of the lamp without overlapping caps.
void lightGuide(Geo g, float x, std::span<const V2> path, float width, float tip = 1.f) {
    constexpr Mat ruby{0x9d091a,.17f,.29f,.65f};
    constexpr Mat shoulder = lit(0xff0719, 1.7f);
    constexpr Mat filament = lit(0xff3021, 3.8f);
    constexpr std::array finish{ruby, shoulder, filament, shoulder, ruby};
    auto section = [&](std::size_t i) {
        const V2 p = path[i];
        const V2 before = unit(p - path[i ? i-1 : 0]);
        const V2 after = unit(path[std::min(i+1,path.size()-1)] - p);
        const V2 normal = right(unit(before + after));
        const float scale = i == 0 || i+1 == path.size() ? tip : 1.f;
        const V2 miter = normal * (.5f * width * scale / dot(normal,right(i ? before : after)));
        auto point = [&](float t, float depth) {
            const V2 yz = p + miter*t;
            return V3{x-depth,yz.x,yz.y};
        };
        return std::array{point(-1,-.001f), point(-1,.003f), point(-.48f,.007f),
                          point(.48f,.007f), point(1,.003f), point(1,-.001f)};
    };
    auto previous = section(0);
    auto cap = [&](const auto& rim) {
        g.quad(rim[0],rim[5],rim[4],rim[1],ruby);
        g.quad(rim[1],rim[4],rim[3],rim[2],shoulder);
    };
    cap(previous);
    for (std::size_t i = 1; i < path.size(); ++i) {
        const auto next = section(i);
        for (std::size_t j = 0; j < finish.size(); ++j)
            g.quad(previous[j],previous[j+1],next[j+1],next[j],finish[j]);
        previous = next;
    }
    std::reverse(previous.begin(),previous.end());
    cap(previous);
}

// The face sits below the rolled lip. Two downlights pick out the stamped
// numerals, leaving the enamel dark enough to read beside the brake lights.
void plateLamps(Geo g, float w, float h) {
    for (float side : {-1.f,1.f}) {
        const float y = side*.51f*w;
        g.box({-.007f,y,h-.004f},{.019f,.43f*w,.010f},steel(0x394049));
        g.box({-.010f,y,h-.009f},{.010f,.32f*w,.003f},lit(0xffedce,2.2f));
        const float bolt = side*(w-.022f);
        g.cone({.001f,bolt,0},{-.004f,bolt,0},.005f,.0035f,steel(0xb0b6b6),6);
    }
}

void registration(Geo g, std::string_view code, float w, float h, float mountDepth) {
    constexpr Mat frame = steel(0x343d46,.55f); // Seldom a pixel wide on the road: a shiny one flickers in the sun.
    auto rim = [&](float x, float inset) {
        const float y = w-inset, z = h-inset, r = .010f-.5f*inset;
        return std::array<V3,8>{{{x,-y,-z+r},{x,-y,z-r},{x,-y+r,z},{x,y-r,z},
                                 {x,y,z-r},{x,y,-z+r},{x,y-r,-z},{x,-y+r,-z}}};
    };
    auto edge = rim(.016f,.004f);
    auto fill = [&](Mat m) {
        g.quad(edge[0],edge[1],edge[4],edge[5],m);
        g.quad(edge[1],edge[2],edge[3],edge[4],m);
        g.quad(edge[5],edge[6],edge[7],edge[0],m);
    };
    std::reverse(edge.begin(),edge.end());
    fill(frame);
    std::reverse(edge.begin(),edge.end());
    auto band = [&](float x, float inset, Mat m) {
        const auto next = rim(x,inset);
        for (std::size_t i = 0; i < edge.size(); ++i) {
            const auto j = (i+1)%edge.size();
            g.quad(edge[i],edge[j],next[j],next[i],m);
        }
        edge = next;
    };
    band(-.004f,0,frame);
    band(-.007f,.004f,frame);
    band(-.007f,.008f,frame);
    band(0,.011f,Mat{0x111820,.43f});
    fill(Mat{0x1b3242,.34f,.18f,.62f});
    if (mountDepth > 0) {
        for (float side : {-1.f,1.f})
            g.box({.014f+.5f*mountDepth,side*.45f*w,0},{mountDepth,.025f,.78f*h},frame);
    }
    const bool header = h > .065f;
    const float height = std::min((header ? 1.18f : 1.50f)*h, (2*w-.056f)/(.55f*code.size()));
    g.text({-.002f,0,header ? -.15f*h : .05f*h},{0,1,0},Up,code,height,lit(0xffefd4,1.55f),.55f);
    if (header)
        g.text({-.002f,0,.53f*h},{0,1,0},Up,"PORT SABLE",.029f,lit(0x9ad8e3,1.1f));
    plateLamps(g,w,h);
}

void rearTrim(Geo g, const Spec& car) {
    switch (car.model) {
    case Model::Kestrel:
        // Raised hooked guides over the two forked lenses. The two folded
        // grille vanes end just short of the exhaust heat shields.
        for (float s : {-1.f,1.f}) {
            const std::array hook{V2{.382f*s,.658f},V2{.454f*s,.695f},
                                  V2{.805f*s,.695f},V2{.860f*s,.695f}};
            lightGuide(g,-2.290f,hook,.025f,.74f);
            for (float z : {.383f,.456f}) {
                V3 a{-2.263f,.195f*s,z}, b{-2.237f,.539f*s,z+.024f};
                if (s < 0) std::swap(a,b);
                const V3 lip{.035f,0,.012f};
                g.quad(a,a+lip,b+lip,b,steel(0x414a53));
                g.quad(a,b,b-.006f*Up,a-.006f*Up,steel(0x918a86,.25f));
            }
        }
        registration(g.local({-2.276f,0,.425f}),car.registration,.206f,.078f,.074f);
        break;
    case Model::Alba: {
        std::array<V2,33> arch;
        for (int i = -16; i <= 16; ++i) {
            const float t = i / 16.f;
            arch[i+16] = {.865f*t,.854f-.081f*t*t};
        }
        lightGuide(g,-2.422f,arch,.025f);
        // The hotel's registration is stamped into the original bumper.
        plateLamps(g.local({-2.406f,0,.531f}),.196f,.081f);
        break;
    }
    case Model::Vesper:
        for (float s : {-1.f,1.f}) {
            const std::array blade{V2{.896f*s,.470f},V2{.791f*s,.682f},V2{.755f*s,.755f}};
            lightGuide(g,-2.176f,blade,.035f,.70f);
        }
        registration(g.local({-2.190f,0,.347f}),car.registration,.191f,.072f,.059f);
        break;
    case Model::Halcyon:
        for (float s : {-1.f,1.f}) {
            const std::array bracket{V2{.702f*s,.758f},V2{.844f*s,.758f},
                                     V2{.844f*s,.464f},V2{.702f*s,.464f}};
            lightGuide(g,-2.245f,bracket,.027f,.50f);
        }
        registration(g.local({-2.321f,0,.708f}),car.registration,.184f,.051f,.175f);
        break;
    case Model::Kite:
    case Model::Wraith: {
        const bool kite = car.model == Model::Kite;
        for (float s : {-1.f,1.f}) {
            if (kite) {
                const std::array wing{V2{.018f*s,.902f},V2{.092f*s,.965f}};
                lightGuide(g,-1.039f,wing,.017f);
            } else {
                const std::array spar{V2{.101f*s,.740f},V2{.101f*s,.850f}};
                lightGuide(g,-1.065f,spar,.023f);
            }
        }
        const Frame mount = pose(kite ? V3{-1.020f,0,.782f} : V3{-1.102f,0,.679f},
                                 0,radians(-9));
        g.beam(kite ? V3{-.976f,0,.864f} : V3{-1.022f,0,.761f},
               mount.point({.012f,0,.023f}),.028f,.014f,steel(0x434950));
        registration(g.local(mount),car.registration,.108f,.053f,0);
        break;
    }
    case Model::P1:
        registration(g.local({-2.241f,0,.323f}),car.registration,.183f,.071f,.045f);
        break;
    case Model::MissionS:
        // The angled plate and its light tubes are part of the rear valance.
        break;
    case Model::SVJ:
        registration(g.local({-2.360f,0,.254f}),car.registration,.183f,.071f,.052f);
        // Turn the two mounting tabs up into the sloping diffuser roof.
        for (float side : {-1.f,1.f})
            g.box({-2.301f,side*.08235f,.288f},{.012f,.023f,.035f},steel(0x343d46,.30f));
        break;
    default:
        registration(g.local(car.plate),car.registration,car.bike?.115f:.18f,car.bike?.053f:.07f,.015f);
        break;
    }
}

void activeLamps(Geo g, const Vehicle& v, bool dark) {
    const Mat brake = v.braking ? lit(0xff2714, 16) : dark ? lit(0xff2012, 2.4f) : Mat{0x891122,.16f,.37f,.08f};
    constexpr Mat reverse = lit(0xfff6e8, 6);
    const auto pair = [&](float x, V2 a, V2 b, float width, Mat m) {
        optic(g, x, a, b, width, m);
        optic(g, x, {-a.x, a.y}, {-b.x, b.y}, width, m);
    };
    // Dark seams separate the individual reflector cells even at full brightness.
    const auto stops = [&](float x, V2 a, V2 b, float width, int count) {
        const V2 gap = .003f*unit(b-a);
        for (int i = 0; i < count; ++i)
            pair(x,lerp(a,b,float(i)/count)+gap,lerp(a,b,float(i+1)/count)-gap,width,brake);
    };
    const auto centerStop = [&](float x, float z, float halfWidth, float depth) {
        g.box({x+.5f*depth,0,z},{depth,2*halfWidth+.012f,.022f},steel(0x262632));
        optic(g,x,{-halfWidth,z},{halfWidth,z},.014f,brake);
    };
    const bool backing = v.gear == -1;
    switch (v.model) {
    case Model::Kestrel:
        centerStop(-2.303f,.721f,.121f,.062f);
        stops(-2.290f, {.455f,.634f}, {.860f,.634f}, .032f, 5);
        if (backing) pair(-2.290f, {.306f,.634f}, {.401f,.634f}, .026f, reverse);
        break;
    case Model::Alba:
        centerStop(-2.420f,.806f,.214f,.010f);
        stops(-2.420f, {.525f,.719f}, {.843f,.719f}, .033f, 2);
        if (backing) pair(-2.420f, {.365f,.719f}, {.472f,.719f}, .025f, reverse);
        break;
    case Model::Vesper:
        centerStop(-2.168f,.762f,.150f,.012f);
        stops(-2.176f, {.826f,.470f}, {.685f,.755f}, .032f, 3);
        if (backing) pair(-2.176f, {.508f,.485f}, {.608f,.485f}, .025f, reverse);
        break;
    case Model::Halcyon:
        centerStop(-2.322f,.650f,.108f,.023f);
        stops(-2.245f, {.778f,.515f}, {.778f,.707f}, .040f, 3);
        if (backing) pair(-2.245f, {.670f,.515f}, {.670f,.601f}, .026f, reverse);
        break;
    case Model::Kite:
        stops(-1.039f, {.014f,.871f}, {.089f,.934f}, .021f, 1);
        break;
    case Model::Wraith:
        optic(g, -1.065f, {-.066f,.773f}, {.066f,.773f}, .026f, brake);
        pair(.935f, {.084f,.747f}, {.106f,.827f}, .019f, lit(0x52dce8, 4));
        break;
    case Model::P1:
        centerStop(-.650f,1.107f,.055f,.064f);
        stops(-2.226f, {.476f,.624f}, {.681f,.718f}, .024f, 4);
        if (backing) pair(-2.226f, {.757f,.506f}, {.825f,.611f}, .021f, reverse);
        break;
    case Model::MissionS:
        stops(-2.258f, {.544f,.661f}, {.786f,.653f}, .016f, 6);
        if (backing) pair(-2.258f, {.453f,.664f}, {.525f,.662f}, .015f, reverse);
        break;
    case Model::SVJ:
        centerStop(-2.326f,.805f,.273f,.028f);
        stops(-2.340f, {.463f,.653f}, {.847f,.682f}, .024f, 3);
        if (backing) pair(-2.340f, {.333f,.644f}, {.428f,.651f}, .021f, reverse);
        break;
    case Model::Gannet: gannetLamps(g,brake,backing); break;
    case Model::Monarch: monarchLamps(g,brake,backing); break;
    case Model::Relay: relayLamps(g,brake,backing); break;
    case Model::Peregrine: peregrineLamps(g,brake,backing); break;
    case Model::Caldera: calderaLamps(g,brake,backing); break;
    case Model::Meridian: meridianLamps(g,brake,backing); break;
    case Model::Tern: ternLamps(g,brake,backing); break;
    case Model::Parallax: parallaxLamps(g,brake,backing); break;
    case Model::Marlin: marlinLamps(g,brake,backing); break;
    case Model::Aster: asterLamps(g,brake,backing); break;
    case Model::Brontide: brontideLamps(g,brake,backing); break;
    case Model::Stingray: stingrayLamps(g,brake,backing); break;
    case Model::GoldWing: goldWingLamps(g,brake,backing); break;
    case Model::Chiron: chironLamps(g,brake,backing); break;
    case Model::Jesko: jeskoLamps(g,brake,backing); break;
    case Model::Huayra: huayraLamps(g,brake,backing); break;
    case Model::LaFerrari: laFerrariLamps(g,brake,backing); break;
    case Model::Nevera: neveraLamps(g,brake,backing); break;
    case Model::Valkyrie: valkyrieLamps(g,brake,backing); break;
    case Model::AMGOne: amgOneLamps(g,brake,backing); break;
    case Model::McLarenF1: mclarenF1Lamps(g,brake,backing); break;
    case Model::Revuelto: revueltoLamps(g,brake,backing); break;
    case Model::FordGT: fordGTLamps(g,brake,backing); break;
    case Model::GT3RS: gt3RSLamps(g,brake,backing); break;
    case Model::F40: f40Lamps(g,brake,backing); break;
    case Model::GTR: gtRLamps(g,brake,backing); break;
    case Model::LFA: lfaLamps(g,brake,backing); break;
    case Model::H2R: h2RLamps(g,brake,backing); break;
    case Model::Panigale: panigaleLamps(g,brake,backing); break;
    case Model::M1000RR: m1000RRLamps(g,brake,backing); break;
    case Model::R1M: r1MLamps(g,brake,backing); break;
    case Model::Fireblade: firebladeLamps(g,brake,backing); break;
    case Model::RSV4: rsv4Lamps(g,brake,backing); break;
    case Model::GSXR: gsxrLamps(g,brake,backing); break;
    case Model::Hayabusa: hayabusaLamps(g,brake,backing); break;
    case Model::ZX14: zx14Lamps(g,brake,backing); break;
    case Model::SuperDuke: superDukeLamps(g,brake,backing); break;
    case Model::Streetfighter: streetfighterLamps(g,brake,backing); break;
    case Model::SpeedTriple: speedTripleLamps(g,brake,backing); break;
    case Model::Brutale: brutaleLamps(g,brake,backing); break;
    case Model::Ego: egoLamps(g,brake,backing); break;
    case Model::Lightning: lightningLamps(g,brake,backing); break;
    case Model::H2SX: h2SXLamps(g,brake,backing); break;
    case Model::Diavel: diavelLamps(g,brake,backing); break;
    case Model::Rocket: rocketLamps(g,brake,backing); break;
    case Model::S1000XR: s1000XRLamps(g,brake,backing); break;
    case Model::SuperAdventure: superAdventureLamps(g,brake,backing); break;
    case Model::Civic: civicLamps(g,brake,backing); break;
    case Model::RAV4: rav4Lamps(g,brake,backing); break;
    case Model::Model3: model3Lamps(g,brake,backing); break;
    case Model::Vale: valeLamps(g,brake,backing); break;
    case Model::Alder: alderLamps(g,brake,backing); break;
    case Model::Headland: headlandLamps(g,brake,backing); break;
    }
}

constexpr Mat foilCarbon{0x29333d, .26f, .34f};
constexpr Mat chrome = steel(0xcbd4da,.17f);
constexpr float trayDepth = .045f;

// Both skins share the round nose and split at the machined trailing edge.
template<int rows, int cols, class Sample>
void foilSkin(Geo blade, const float (&span)[rows], const V3 (&section)[cols],
              Mat skin, Mat trim, Sample sample) {
    V3 upper[rows][cols], lower[rows][cols];
    for (int i = 0; i < rows; ++i) {
        for (int j = 0; j < cols; ++j) {
            const auto [a,b] = sample(span[i],section[j]);
            upper[i][j] = a;
            lower[i][j] = b;
        }
    }
    auto surface = [&](const auto& points, bool top) {
        for (int i = 0; i < rows; ++i) {
            V3 previous{};
            for (int j = 0; j < cols; ++j) {
                const V3 p = points[i][j];
                const V3 across = points[std::min(i+1,rows-1)][j] - points[std::max(0,i-1)][j];
                const V3 next = j+1 < cols ? unit(points[i][j+1]-p) : V3{};
                const V3 along = previous + next;
                previous = next;
                const V3 n = cross(across,j == 0 ? Up : (top ? along : -along));
                const auto d = blade.vertex(p,n,{span[i],section[j].x},top ? skin : foilCarbon);
                if (!i || !j) continue;
                const auto a = d-cols-1, b = d-1, c = d-cols;
                blade.face(a,top ? b : c,d);
                blade.face(a,d,top ? c : b);
            }
        }
    };
    surface(upper,true);
    surface(lower,false);
    for (int i = 1; i < rows; ++i)
        blade.quad(upper[i-1][cols-1],upper[i][cols-1],lower[i][cols-1],lower[i-1][cols-1],trim);
    for (int i : {0,rows-1}) {
        for (int j = 1; j < cols; ++j) {
            const int a = i ? j : j-1, b = i ? j-1 : j;
            if (j == 1) blade.tri(upper[i][a],upper[i][b],lower[i][j],trim);
            else blade.quad(upper[i][a],upper[i][b],lower[i][b],lower[i][a],trim);
        }
    }
}

constexpr V3 pinSection{.32f,1.f,-.80f};

void aerofoil(Geo blade, float halfSpan, float chord, float height, Mat skin, Mat trim) {
    constexpr V3 section[] = {
        {0,0,0}, {.008f,.145f,-.092f}, {.025f,.30f,-.24f}, {.075f,.61f,-.47f},
        {.17f,.89f,-.69f}, pinSection, {.52f,.92f,-.69f}, {.74f,.72f,-.31f},
        {.87f,.66f,.05f}, {.95f,.71f,.34f}, {1.f,.82f,.60f}
    };
    constexpr float span[] = {-1.f,-.97f,-.93f,-.85f,-.74f,-.5f,0,.5f,.74f,.85f,.93f,.97f,1.f};
    foilSkin(blade,span,section,skin,trim,[&](float t, V3 profile) {
        const float tip = sat((std::abs(t)-.74f)/.26f);
        const float sweep = tip*tip;
        const float scale = height * (1.f - .22f*sweep);
        const float crown = scale - height*.14f*t*t;
        const auto [u,top,bottom] = profile;
        const float x = lerp(.07f*sweep,1.f-.10f*sweep,u);
        const V2 plan{-chord*x,halfSpan*t};
        return std::pair{V3{plan,crown*top},V3{plan,(bottom > 0 ? crown : scale)*bottom}};
    });
}

// The hinge line is only 4 mm from the forward return. Taper the bearing
// up to the pivot and leave the bottom open where it sits on the tray.
void hingeBearing(Geo base, float station, float height) {
    const float floor = height-trayDepth;
    constexpr Mat graphite = steel(0x414951);
    const auto cheek = [&](float y) {
        return std::array<V3,5>{{{.002f,y,floor},{.002f,y,-.006f},{0,y,0},
                                 {-.009f,y,-.007f},{-.014f,y,floor}}};
    };
    const auto a = cheek(station-.024f), b = cheek(station+.024f);
    for (int i = 0; i < 4; ++i)
        base.quad(a[i],b[i],b[i+1],a[i+1],graphite);
    base.quad(a[0],a[1],a[3],a[4],graphite);
    base.tri(a[1],a[2],a[3],graphite);
    base.quad(b[4],b[3],b[1],b[0],graphite);
    base.tri(b[3],b[2],b[1],graphite);
}

void pivot(Geo g, V3 center, float halfWidth, float radius) {
    const V3 axle{0,halfWidth,0};
    g.tube(center-axle,center+axle,radius,steel(0x54616d),12);
    for (float side : {-1.f,1.f}) {
        const V3 end = center+side*axle;
        g.cone(end,end+V3{0,.002f*side,0},radius*.78f,radius*.60f,chrome,6);
    }
}

void actuator(Geo base, Frame hinge, float chord, float height, float station) {
    constexpr float footRadius = .009f;
    const V3 foot{-.82f * chord, station, height-trayDepth+footRadius};
    const V3 pin{-pinSection.x * chord, station, -.020f};
    const V3 shaft = unit(hinge.point(pin)-foot);
    const V3 collar = foot + shaft*(.42f*chord);
    base.tube(foot,collar,.007f,steel(0x56626d,.25f),10,false);
    base.cone(collar-.010f*shaft,collar,.0085f,.0075f,chrome,10);
    base.tube(collar,hinge.point(pin),.0045f,chrome,10,false);
    pivot(base,foot,.019f,footRadius);
    pivot(base.local(hinge),pin,.015f,pinSection.z*height-pin.z+.0005f);
}

void airbrake(Geo g, const Spec& s, float deployment) {
    constexpr float chord = .365f, height = .015f;
    const Geo base = g.local({-1.780f,0,.805f});
    const Frame hinge = pose({}, 0, -radians(55) * deployment);
    aerofoil(base.local(hinge), .660f, chord, height, lacquer(s.color), steel(0xb88a52));
    for (float side : {-1.f, 1.f}) {
        hingeBearing(base, .432f * side, height);
        actuator(base, hinge, chord, height, .342f * side);
    }
}

void stabilizers(Geo g, const Spec& s, float deployment) {
    constexpr float chord = .270f, height = .014f;
    const Frame hinge = pose({}, 0, -radians(65) * deployment);
    for (float side : {-1.f, 1.f}) {
        const Geo base = g.local({-1.805f,.630f*side,.830f}, -side * Pi * .5f);
        aerofoil(base.local(hinge), .325f, chord, height, lacquer(s.color), steel(0xce8459));
        hingeBearing(base, -.192f, height);
        hingeBearing(base, .192f, height);
        actuator(base, hinge, chord, height, 0);
    }
}

constexpr float p1Post = .460f;

Mesh p1Blade(V3 hinge) {
    Mesh mesh;
    Geo blade = Geo{mesh}.local(-hinge);
    constexpr float span[] = {
        -.697f,-.691f,-.677f,-.651f,-.620f,-.580f,-.540f,-.500f,-.460f,-.420f,-.380f,-.340f,-.28f,-.16f,
        0,.16f,.28f,.340f,.380f,.420f,.460f,.500f,.540f,.580f,.620f,.651f,.677f,.691f,.697f
    };
    // Chord fraction, then offsets from the deck for the painted face and
    // the hollowed underside. The flap narrows as the shoulders rise.
    constexpr V3 profile[] = {
        {0,-.011f,-.011f},{.004f,-.006f,-.015f},{.015f,-.003f,-.019f},
        {.045f,-.001f,-.022f},{.12f,0,-.024f},{.27f,.001f,-.026f},
        {.45f,.001f,-.025f},{.60f,0,-.022f},{.76f,-.001f,-.016f},
        {.91f,-.001f,-.010f},{.985f,0,-.006f},{1,0,-.004f}
    };
    const Mat paint = lacquer(spec(Model::P1).color);
    const auto slot = [](float y) { return -2.074f-.041f*smooth(.21f,.697f,std::abs(y)); };
    for (bool flap : {false,true}) {
        foilSkin(blade,span,profile,paint,flap ? steel(0x949da3,.22f) : foilCarbon,
                 [&](float y, V3 p) {
            const float corner = .013f*smooth(.676f,.697f,std::abs(y));
            const float x = flap ? lerp(slot(y)-.005f,-2.195f+corner,p.x)
                                 : lerp(-1.800f-corner,slot(y),p.x);
            const float z = p1WingHeight(x,y);
            const float scale = flap ? .63f : 1.f;
            return std::pair{V3{x,y,z+scale*p.y},V3{x,y,z+scale*p.z}};
        });
    }
    for (float side : {-1.f,1.f}) {
        for (float y : {side*p1Post,side*.674f}) {
            const float x = slot(y);
            const V3 bridge{x,y,p1WingHeight(x,y)-.012f};
            blade.beam(bridge+V3{.048f,0,.004f},bridge-V3{.053f,0,.002f},.014f,.010f,foilCarbon);
        }
        pivot(blade,{hinge.x,side*p1Post,hinge.z},.018f,.010f);
    }
    return mesh;
}

void p1Wing(Geo g, float deployment) {
    constexpr float x = -1.967f;
    const float crown = p1WingHeight(x,p1Post);
    const V3 hinge{x,0,crown-.030f};
    static const Mesh blade = p1Blade(hinge);
    // Clear the 4 mm rim vertically. The last part of the stroke is reserved
    // for braking, in step with the load curve in aeroLoads.
    const float lift = .300f*smooth(0,.72f,deployment);
    const float angle = 9.f*smooth(.055f,.300f,lift)+20.f*smooth(.72f,1.f,deployment);
    g.mesh.append(blade,g.frame.compose(pose(hinge+lift*Up,0,-radians(angle))));
    for (float y : {-p1Post,p1Post}) {
        const V3 foot{x,y,crown-trayDepth};
        const V3 pin{x,y,hinge.z+lift};
        g.cone(foot-.010f*Up,foot+.006f*Up,.024f,.018f,foilCarbon,16);
        g.tube(foot+.006f*Up,foot+.009f*Up,.016f,chrome,16);
        g.tube(foot+.009f*Up,pin,.010f,chrome,16,false);
        g.cone(pin-.008f*Up,pin,.011f,.013f,steel(0x4d575f),12,false);
    }
}

// Sweep a U-shaped casting over the disc. The inner channel stays open for
// the rotor, with the pad faces inset on either side of its swept track.
void caliper(Geo hub, float offset, const Spec& s, bool front, Mat finish) {
    Geo jaw = hub.local({0,offset,0}, 0, radians(front ? 160.f : 21.f));
    const float radius = s.brakeDiscRadius(front);
    const bool compact = everyday(s.model);
    const float span = compact ? (front ? .38f : .31f) : (front ? .48f : .39f);
    const float width = s.bike ? .018f : compact ? .026f : .032f;
    const float slot = s.bike ? .005f : .016f;
    const float depth = s.bike ? .033f : .048f;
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
    if (s.model==Model::Halcyon || s.model==Model::Relay ||
        s.model==Model::Meridian || s.model==Model::Parallax) return;
    const Mat finish{s.caliper, .32f, .46f};
    for (int i = 0; i < 4; i += s.bike ? 2 : 1) {
        const Geo hub = g.local(localWheelCarrier(v, i));
        const bool front = i < 2;
        if (s.rimBrakes()) {
            caliper(hub, front ? -.056f : .067f, s, front, finish);
        } else if (s.bike) {
            if (front) {
                for (float side : {-1.f, 1.f})
                    caliper(hub, side * .052f, s, front, finish);
            } else {
                caliper(hub, .066f, s, front, finish);
            }
        } else {
            caliper(hub, i % 2 ? .030f : -.030f, s, front, finish);
        }
    }
}

} // namespace

void fixedTrim(Geo g, const Spec& s) {
    rearTrim(g, s);
}

// Inner lip centers and half openings from the matching coachwork.
template<class Jet>
static void tailpipes(Geo body, const Spec& s, const Jet& jet) {
    const auto socket=[&](V3 offset={}, float pitch=0.f, float yaw=0.f) {
        const V3 p=s.tailpipe+offset;
        for (float side:{1.f,-1.f}) {
            jet(body.local({p.x,side*p.y,p.z},side*yaw,pitch),{s.outlet,s.outlet},{},
                s.bike?.47f:.70f,side*1.9f+offset.y*16+offset.z*12);
            if (p.y==0) break;
        }
    };
    const auto rightCan=[&](float pitch,float yaw=0.f) {
        jet(body.local(s.tailpipe,yaw,pitch),{s.outlet,s.outlet},{},.47f,1.9f);
    };
    switch (s.model) {
    case Model::Kestrel:
        for (float side : {-1.f,1.f})
            jet(body.local({-2.296f,side*.679f,.425f}),{.073f,.056f},{side*.017f,0},.84f,side*1.7f);
        break;
    case Model::Vesper:
        jet(body.local({-2.198f,0,.566f}),{.157f,.092f},{},.95f,3.f);
        break;
    case Model::Kite: {
        Geo can = body.local({-.263f,.178f,.226f},-.101f,-.395f);
        jet(can.local({-.388f,0,0}),{.034f,.034f},{},.49f,1.f);
        break;
    }
    case Model::P1:
        jet(body.local({-2.253f,0,.537f}),{.144f,.056f},{},1.f,2.f);
        break;
    case Model::MissionS:
        for (float side : {-1.f,1.f}) {
            for (float z : {.232f,.37f}) {
                const float x = -2.173f-.398f*(z-.232f);
                jet(body.local({x,side*.527f,z}),{.052f,.052f},{0,-.398f*.052f},.64f,side*1.6f+17*z);
            }
        }
        break;
    case Model::SVJ:
        for (float side : {-1.f,1.f})
            jet(body.local({-2.372f,side*.31f,.476f}),{.065f,.065f},{0,-.118f*.065f},.9f,side*2.f);
        break;
    case Model::LaFerrari:
    case Model::Stingray:
        // The socket is halfway between the two tips on each side.
        for (float side : {-1.f,1.f}) {
            for (float offset : {-.058f,.058f}) {
                const V3 lip{s.tailpipe.x,side*(s.tailpipe.y+offset),s.tailpipe.z};
                jet(body.local(lip),{s.outlet,s.outlet},{},.64f,side*1.9f+17*offset);
            }
        }
        break;
    case Model::Chiron: socket(); socket({0,0,-.134f}); break;
    case Model::Huayra: socket(); socket({0,0,-.123f}); break;
    case Model::McLarenF1: socket(); socket({0,.101f,0}); break;
    case Model::GTR: socket(); socket({0,.142f,0}); break;
    case Model::LFA: socket(); socket({0,-s.tailpipe.y,.209f-s.tailpipe.z}); break;
    case Model::AMGOne:
        socket();
        for (float side:{-1.f,1.f})
            jet(body.local(s.tailpipe+V3{.012f,side*.045f,-.088f}),{.023f,.023f},{},.4f,side*2.f);
        break;
    case Model::Civic:
    case Model::Alder: rightCan(0); break;
    case Model::Vale: rightCan(-.30f); break;
    case Model::H2R: rightCan(-.51f,-.14f); break;
    case Model::M1000RR: rightCan(-.49f,-.10f); break;
    case Model::R1M: rightCan(-.73f,-.13f); break;
    case Model::Fireblade: rightCan(-.76f,-.047f); break;
    case Model::RSV4: rightCan(-.47f); break;
    case Model::GSXR: rightCan(-.52f,-.058f); break;
    case Model::SuperDuke: rightCan(-.46f); break;
    case Model::Streetfighter: socket({},-.38f,-.35f); break;
    case Model::SpeedTriple: {
        const Geo can=body.local(s.tailpipe,0,-.6435011f);
        for (float z:{-.029f,.029f})
            jet(can.local({0,0,z}),{.0225f,.0225f},{},.47f,z*67);
        break;
    }
    case Model::Brutale: socket({},-.47f,-.067f); socket({.018f,-.003f,.075f},-.53f,-.062f); break;
    case Model::H2SX:
    case Model::S1000XR: rightCan(-.42f); break;
    case Model::SuperAdventure:
        for (float z:{-.043f,.043f})
            jet(body.local(s.tailpipe+V3{-.006f,0,z}),{s.outlet,s.outlet},{},.47f,35*z);
        break;
    case Model::Diavel:
        for (int col=0;col<2;++col) for (int row=0;row<2;++row)
            jet(body.local(diavelOutlet(s,col,row)),{s.outlet,s.outlet},{},.4f,2.f*col+row);
        break;
    case Model::Rocket:
        socket();
        jet(body.local(s.tailpipe+V3{-.021f,.017f,.108f}),{s.outlet,s.outlet},{},.47f,3.7f);
        break;
    case Model::Alba:
    case Model::Halcyon:
    case Model::Wraith:
        break;
    default:
        if (s.outlet>0) for (float side : {-1.f,1.f}) {
            const V3 lip{s.tailpipe.x,side*s.tailpipe.y,s.tailpipe.z};
            jet(body.local(lip),{s.outlet,s.outlet},{},s.bike?.47f:.79f,side*1.9f);
            if (s.tailpipe.y==0) break;
        }
        break;
    }
}

void exhaust(Geo body, const Vehicle& v, double time) {
    const float pulse = sat(v.exhaustPulse) * (1.f - v.burn); // The nitro swallows the bangs.
    const Spec& s = spec(v.model);
    if (pulse <= 0 || s.electric) return;

    const float rev = sat(v.rpm / s.redline);
    const float speed = sat(v.speed() / 65.f);
    const float slip = dot(v.velocity.xy(),right(dir(v.yaw))) - .5f*s.wheelbase*v.yawRate;
    const float drift = clamp(-.009f*slip,-.14f,.14f);
    const float reach = pulse * (.69f + .18f*rev + .09f*speed + .08f*v.accelDemand);
    const float heat = std::sqrt(pulse);
    const float flicker = float(std::fmod(time*71.,double(Tau)));
    const bool quadTips = v.model == Model::MissionS || v.model == Model::Stingray;

    // Work in the pipe's frame. The cut of the lip skews the first section
    // along X, while the gas itself travels straight out of the bore.
    const auto jet = [&](Geo pipe, V2 bore, V2 cut, float length, float seed) {
        const float phase = flicker + seed;
        const float extent = length*reach*(1.f + .085f*std::sin(phase));
        const auto path = [&](float t) {
            const float bend = extent*t*t;
            return V3{-extent*t, bend*(drift + .044f*std::sin(phase-7*t)),
                      bend*(.054f - .04f*speed + .043f*std::cos(phase-9*t))};
        };
        const auto rim = [&](float angle, float t) {
            const V2 d = dir(angle)*heat;
            return V3{dot(cut,d)*sat(1.f-5*t),d.x*lerp(bore.x,bore.y,t),d.y*bore.y};
        };
        const auto glow = [&](V3 p, RGB color, float power) {
            return pipe.vertex(p,{-1,0,0},{},{color,.5f,0,power*heat,Surface::Spill});
        };

        // Catch the blue flash on the lip when viewed directly from behind.
        const auto center = glow({},0xc6f4ff,4.f);
        for (int i = 0; i < 8; ++i) glow(rim(i*Tau/8,0),0x426dff,0);
        for (int i = 0; i < 8; ++i) pipe.face(center,center+1+(i+1)%8,center+1+i);

        // Cross translucent sheets through the hot center. Split their ends
        // as the white flame breaks up, leaving blue along the open edges.
        const int sheets = quadTips ? 2 : 3;
        for (int i = 0; i < sheets; ++i) {
            const float angle = Pi*i/sheets + .18f*std::sin(phase);
            const float curl = std::sin(phase + 2.4f*i);
            const auto section = [&](float t, float width, RGB color, float power) {
                const V3 p = path(t);
                const V3 edge = width*rim(angle + t*curl,t);
                const auto a = glow(p-edge,0x214bff,0);
                glow(p,color,power/sheets);
                glow(p+edge,0x214bff,0);
                return a;
            };
            const auto a = section(0,.82f,0x548aff,8);
            section(.19f,1.13f,0xcdedff,19);
            section(.46f+.06f*curl,.66f,0x6abaff,9);
            const auto tip = glow(path(.74f+.12f*curl) + .44f*rim(angle,.8f),0x4759ff,0);
            for (auto b : {a,a+3}) {
                for (auto j : {b,b+1}) {
                    pipe.face(j,j+3,j+4);
                    pipe.face(j,j+4,j+1);
                }
            }
            pipe.face(a+6,tip,a+7);
            pipe.face(a+7,tip,a+8);
        }

        // Fuel that burns outside the pipe wraps it in a torn orange skin.
        const float wide = std::max(bore.x,bore.y)*heat;
        const auto skin = [&](RGB color, float power, float left) { return torn(color,power*heat,.9f,left,24.62f); };
        const std::array<std::pair<V2,Mat>,4> rings{{{{.8f*wide,.05f*extent},skin(0xffdf9a,5,.42f)},{{1.1f*wide,.33f*extent},skin(0xffb452,8,.78f)},
                                                    {{1.15f*wide,.66f*extent},skin(0xff6e1e,6,.52f)},{{.8f*wide,1.05f*extent},skin(0xf03c0c,3,0)}}};
        sleeve(pipe.local({},0,.5f*Pi).local({},seed),rings,quadTips ? 5 : 8,{2,1.3f});
    };

    tailpipes(body,s,jet);
}

// Nitro burns as one steady stream, blue around a white core with standing waves in it. It breathes a little and
// never breaks. The frame looks ahead, so the stream leaves along -X.
void nitroStream(Mesh& out, const Frame& f, V2 bore, const Frame& eye, float heat, double time) {
    const float breath = 1.f + .03f*std::sin(float(std::fmod(time*23.,double(Tau)))) + .02f*std::sin(float(std::fmod(time*41.,double(Tau))));
    // A flat outlet still makes a nearly round jet. It thins and cools from white to blue on the way.
    const float width = std::sqrt(bore.x*bore.y), reach = heat*breath*(.85f + 7.f*width);
    const V2 half{lerp(width,bore.x,.4f),lerp(width,bore.y,.4f)};
    const auto puff = [&](float at, float length, float wide, RGB color, float energy) {
        vapor({out},eye,f.origin-f.x*(at*reach),f.y*(wide*half.x),f.x*(length*reach),f.z*(wide*half.y),color,energy*heat);
    };
    puff(.42f,.58f,2.5f,0x2457ff,11.f);
    constexpr RGB cooling[]{0xf2f9ff,0xd9edff,0xa6d2ff,0x6fb0ff,0x4686ff};
    for (int k = 0; k < 5; ++k) puff(.08f+.16f*k,.21f,1.30f-.15f*k,cooling[k],32.f-5.5f*k);
    for (const float wave : {.24f,.40f,.56f}) puff(wave,.05f,1.30f-.75f*wave,0xe6f4ff,11.f);
    puff(.01f,.05f,1.7f,0x8cc4ff,8.f);
}

// An electric car has no pipes, so its two jets sit low at the tail.
void nitroJet(Tile& out, const Vehicle& v, const Frame& eye, double time) {
    if (v.burn <= 0 || everyday(v.model) || v.overboard || len2(v.p-eye.origin) > 400.f*400.f) return;
    const Spec& s = spec(v.model);
    const Geo body{out.mesh,v.body()};
    const float heat = smooth(0,1,v.burn);
    bool piped = false;
    const auto jet = [&](Geo pipe, V2 bore, V2, float, float) {
        piped = true;
        nitroStream(out.mesh,pipe.frame,bore,eye,heat,time);
    };
    if (!s.electric) tailpipes(body,s,jet);
    if (!piped) for (float side : {-1.f,1.f}) {
        jet(body.local({s.bike ? -.40f*s.length : .03f-.5f*s.length,s.bike ? side*.10f : side*.27f*s.width,s.bike ? .42f : .30f}),{.05f,.05f},{},0,0);
    }
}

void movingParts(Geo g, const Vehicle& v, bool dark) {
    const Spec& s = spec(v.model);
    if (s.model == Model::Vesper) airbrake(g, s, sat(v.aero));
    if (s.model == Model::Halcyon) stabilizers(g, s, sat(v.aero));
    if (s.model == Model::P1) p1Wing(g, sat(v.aero));
    activeLamps(g, v, dark);
    uprights(g, v, s);
}

} // namespace night
