#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat seal = rubber(0x121619);
constexpr Mat graphite = lacquer(0x242b30);
constexpr Mat bright = steel(0xb9bcb8, .21f);
constexpr Mat shadow{0x101519, .26f, .37f};
constexpr Mat trim = steel(0x3e474c);
constexpr Mat lens = glass(0x30414b);
constexpr float rear = -2.418f, nose = 2.34f;
constexpr float bottom = .146f;

// Work on the right half in body space. Mirror both tangents and triangle winding.
void loft(Geo g, float side, int columns, int rows, Mat m, const auto& point, bool reverse = false) {
    const float du = 1.f / columns, dv = 1.f / rows;
    const auto stride = static_cast<std::uint32_t>(rows + 1);
    for (int i = 0; i <= columns; ++i) {
        float u = float(i) / columns;
        for (int j = 0; j <= rows; ++j) {
            float v = float(j) / rows;
            V3 p = point(u, v);
            V3 a = point(sat(u + du * .1f), v) - point(sat(u - du * .1f), v);
            V3 b = point(u, sat(v + dv * .1f)) - point(u, sat(v - dv * .1f));
            V3 n = unit(cross(unit(a), unit(b)), Up);
            if (reverse) n = -n;
            if (p.y == 0.f) n = unit(V3{n.x, 0, n.z}, n);
            p.y *= side;
            n.y *= side;
            auto k = g.vertex(p, n, {u, v}, m);
            if (i && j) {
                auto left = k - stride, above = k - 1;
                if (reverse != (side < 0)) std::swap(left, above);
                g.face(k - stride - 1, above, k);
                g.face(k - stride - 1, k, left);
            }
        }
    }
}

V3 cubic(V3 a, V3 b, V3 c, V3 d, float t) {
    float r = 1.f - t;
    return a*(r*r*r) + b*(3*r*r*t) + c*(3*r*t*t) + d*(t*t*t);
}

// Stations from the trailing lip to the hood edge. Heights at center, roof rail,
// window base and shoulder, then half beam. Limit slopes at every local extremum.
constexpr float sections[][6] = {
    {rear,    .941f, .889f, .853f, .795f, .943f},
    {-2.32f,  .931f, .899f, .879f, .818f, .965f},
    {-2.16f,  .922f, .930f, .934f, .859f, .978f},
    {-1.96f,  .943f, .961f, .968f, .889f, .985f},
    {-1.68f, 1.006f, .997f, .981f, .913f, .990f},
    {-1.43f, 1.082f,1.043f, .978f, .908f, .990f},
    {-1.03f, 1.212f,1.162f, .947f, .880f, .977f},
    {-.63f,  1.310f,1.255f, .920f, .846f, .954f},
    {-.19f,  1.36f, 1.303f, .903f, .818f, .945f},
    { .16f,  1.347f,1.289f, .894f, .810f, .948f},
    { .47f,  1.283f,1.221f, .886f, .807f, .955f},
    { .85f,  1.124f,1.062f, .883f, .814f, .967f},
    {1.14f,   .985f, .928f, .887f, .835f, .980f},
    {1.32f,   .898f, .897f, .902f, .851f, .987f},
    {1.52f,   .841f, .883f, .911f, .860f, .989f},
    {1.79f,   .802f, .853f, .870f, .819f, .985f},
    {2.03f,   .767f, .794f, .788f, .729f, .974f},
    {2.23f,   .730f, .724f, .701f, .641f, .955f},
    {nose,    .687f, .672f, .646f, .585f, .932f}
};

float heightAt(float x, int channel) {
    constexpr int last = int(std::size(sections)) - 1;
    int i = 0;
    while (i + 1 < last && sections[i + 1][0] < x) ++i;
    auto slope = [channel](int j) {
        return (sections[j+1][channel] - sections[j][channel]) / (sections[j+1][0] - sections[j][0]);
    };
    auto tangent = [&](int j) {
        if (!j) return slope(0);
        if (j == last) return slope(last - 1);
        float a = slope(j - 1), b = slope(j);
        return a*b > 0 ? 2*a*b/(a+b) : 0.f;
    };
    float width = sections[i+1][0] - sections[i][0];
    float t = sat((x - sections[i][0]) / width);
    return lerp(sections[i][channel], sections[i+1][channel], t*t*(3-2*t))
         + width*t*(1-t)*((1-t)*tangent(i) - t*tangent(i+1));
}

// Pull the perimeter back, leaving the rear lamp bed nearly straight.
float sweep(float x, float u) {
    float q = u*u, q4 = q*q, q8 = q4*q4;
    return x + smooth(-1.94f, rear, x)*(.032f*q + .172f*q8*q8*q8)
             - smooth(1.935f, nose, x)*(.074f*q + .119f*q8);
}

V3 crown(float x, float u) {
    float beam = heightAt(x,5);
    float rail = .710f - .052f*smooth(-1.15f, rear, x) - .028f*smooth(1.10f, nose, x);
    float belt = beam - .120f - .015f*smooth(-.80f, -1.7f, x);
    float z = heightAt(x,1), e = heightAt(x,2), b = heightAt(x,3);
    float cabin = smooth(-1.7f,-1.12f,x)*smooth(1.32f,.78f,x);
    if (u <= 1) {
        float q = u*u;
        return {sweep(x, u*rail/beam), u*rail, lerp(z,e,q*(.58f + .42f*q))};
    }
    V3 a{x,rail,e}, c{x,belt,b}, d{x,beam,heightAt(x,4)};
    V3 p;
    if (u <= 2) {
        p = cubic(a, a+V3{0,.055f-.014f*cabin, (e-z)*.22f-.024f*cabin},
                  c+V3{0,-.033f,.116f*cabin+.18f*(e-b)}, c, u-1);
    } else {
        p = cubic(c, c+V3{0,.048f,.002f}, d+V3{0,-.008f,(b-d.z)*.57f}, d, u-2);
    }
    p.x = sweep(x,p.y/beam);
    return p;
}

float waist(float x, float t) {
    float doors = smooth(-1.32f,-.62f,x)*smooth(1.38f,.71f,x);
    return .010f*std::sin(Pi*t) - (.030f+.041f*doors)*smooth(.12f,.78f,t)
        + .024f*doors*smooth(.77f,.93f,t) - .035f*smooth(.93f,1.f,t);
}

V3 flank(float x, float t) {
    return {sweep(x,1),heightAt(x,5)+waist(x,t),lerp(heightAt(x,4),bottom,t)};
}

void greenhouse(Geo g, float side, Mat paint) {
    // The windshield and backlight sweep around the corners of the roof.
    auto span = [&](float a, float b, int steps, Mat m) {
        loft(g,side,steps,12,m,[=](float u,float v) {
            float x = lerp(a,b,u);
            float setback = .054f*smooth(0,.43f,x) + .069f*smooth(.43f,1.25f,x)
                          - .071f*smooth(-.30f,-.92f,x) - .113f*smooth(-.92f,-1.96f,x);
            setback *= smooth(rear,-2.f,x)*smooth(nose,1.55f,x);
            return crown(x-setback*v*v,v);
        });
    };
    span(rear,-1.998f,13,paint);
    span(-1.998f,-1.975f,1,seal);
    span(-1.975f,-.915f,22,lens);
    span(-.915f,.455f,28,graphite);
    span(.455f,1.282f,20,lens);
    span(1.282f,1.305f,1,seal);
    span(1.305f,nose,26,paint);

    auto windows = [&](float a, float b, int steps, Mat m, float inset) {
        loft(g,side,steps,8,m,[=](float u,float v) {
            float x = lerp(a,b,u);
            float flow = smooth(-2.16f,-1.81f,x)*smooth(-.98f,-1.81f,x);
            float aPillar = smooth(.68f,1.18f,x)*smooth(1.60f,1.18f,x);
            V3 p = crown(x + .279f*flow*v*v - .111f*aPillar*v*v,1+v);
            p.y -= inset*smooth(0,.08f,v)*smooth(1,.92f,v)
                      *smooth(-1.54f,-1.48f,x)*smooth(1.15f,1.09f,x);
            return p;
        });
    };
    windows(rear,-1.814f,18,paint,0);
    windows(-1.814f,-1.54f,6,graphite,0);
    windows(-1.54f,-1.505f,2,seal,.008f);
    windows(-1.505f,-.329f,29,lens,.008f);
    windows(-.329f,-.277f,2,graphite,.008f);
    windows(-.277f,1.11f,32,lens,.008f);
    windows(1.11f,1.15f,2,seal,.008f);
    windows(1.15f,1.182f,2,graphite,0);
    windows(1.182f,nose,30,paint,0);

    loft(g,side,120,8,paint,[](float u,float v){return crown(lerp(rear,nose,u),2+v);});
    loft(g,side,75,1,graphite,[](float u,float v){
        float x = lerp(-1.811f,1.178f,u);
        V3 p = crown(x,.966f+.034f*v);
        p.z += .002f;
        return p;
    });
    for (int edge : {0,1}) {
        loft(g,side,74,1,seal,[=](float u,float v) {
            float x = edge ? lerp(-1.406f,1.041f,u) : lerp(-1.55f,1.15f,u);
            V3 p = crown(x,edge ? 1.96f+.04f*v : 1+.048f*v);
            p.y += .002f;
            p.z += .002f;
            return p;
        });
    }
    loft(g,side,78,1,bright,[](float u,float v) {
        V3 p = crown(lerp(-1.538f,1.074f,u),2+v*.053f);
        p.z += .003f;
        return p;
    });
}

constexpr float liner = .438f;
constexpr float springLine = .433f;
constexpr float frontCut = .425f, rearCut = .399f;

V3 arch(float x, float radius, float cut, float u) {
    float angle = Pi*u;
    float station = x - cut*std::cos(angle);
    float z = springLine + (2*radius + .116f - springLine)*std::sin(angle);
    float h = heightAt(station,4);
    return flank(station,(h-z)/(h-bottom));
}

void wheelOpening(Geo g, float side, Mat paint, float x, float radius, float cut) {
    auto rim = [=](float u){return arch(x,radius,cut,u);};
    loft(g,side,48,9,paint,[&](float u,float v) {
        V3 p = rim(u);
        float h = heightAt(p.x,4);
        return flank(p.x,v*(h-p.z)/(h-bottom));
    });
    // Rolled wheel lip, then a deep return inside the wheelhouse.
    loft(g,side,48,4,paint,[&](float u,float v) {
        V3 p = rim(u);
        p.y -= .014f*v*v;
        p.z -= .007f*std::sin(Pi*u)*v;
        p.x += .007f*std::cos(Pi*u)*v;
        return p;
    });
    loft(g,side,48,1,seal,[&](float u,float v) {
        V3 p = rim(u);
        p.x += .007f*std::cos(Pi*u);
        p.z -= .007f*std::sin(Pi*u);
        p.y = lerp(p.y-.014f,liner,v);
        return p;
    });
    loft(g,side,48,1,seal,[&](float u,float v) {
        V3 p = rim(u);
        return V3{p.x+.007f*std::cos(Pi*u),liner,lerp(p.z-.007f*std::sin(Pi*u),bottom,v)};
    });
    for (float end : {0.f,1.f}) {
        float station = rim(end).x;
        float h = heightAt(station,4);
        loft(g,side,1,8,seal,[=](float u,float v) {
            V3 p = flank(station,lerp((h-springLine)/(h-bottom),1.f,v));
            p.x += u*.007f*std::cos(Pi*end);
            p.y = lerp(p.y,liner,u);
            return p;
        }, end == 1);
    }
    if (x > 0) return;

    // The floating skirt only overlaps the upper tread. Keep its rolled edge
    // outboard of the rotating disc, including at full bump.
    auto visor = [&](float u,float v) {
        float a = lerp(.155f,.845f,u);
        V3 p = rim(a);
        float chord = std::sin(Pi*u);
        return V3{p.x, .982f + .011f*chord + .002f*std::sin(Pi*v),
                  lerp(p.z-.016f,.594f+.034f*chord,v)};
    };
    loft(g,side,36,4,paint,visor);
    loft(g,side,36,1,trim,[&](float u,float v) {
        return visor(u,1) + V3{0,-.004f*v,-.009f*v};
    });
    loft(g,side,36,1,seal,[&](float u,float v) {
        return lerp(rim(lerp(.155f,.845f,u)),visor(u,0),v);
    });
    for (float u : {0.f,1.f}) {
        loft(g,side,1,1,trim,[&](float a,float v) {
            V3 p = visor(u,v);
            return lerp(p,V3{p.x+(u-.5f)*.108f,.961f,p.z},a);
        },u==0);
    }
}

void undertray(Geo g,float side,float a,float b,int steps) {
    loft(g,side,steps,1,shadow,[=](float u,float v) {
        V3 p = flank(lerp(a,b,u),1);
        return V3{p.x,lerp(liner,p.y,v),bottom};
    },true);
}

float shutLine(int door,float t) {
    if (door == 0) return -1.059f+.319f*smooth(.08f,.77f,t)+.039f*smooth(.70f,.81f,t);
    if (door == 1) return -.301f+.061f*t+.019f*std::sin(Pi*t);
    return 1.027f-.057f*t-.053f*smooth(.69f,.81f,t);
}

void coachDoors(Geo g,float side,Mat paint,float a,float b) {
    auto edge = [=](int i,float t) {
        return i < 0 ? a : i > 2 ? b : shutLine(i,t);
    };
    constexpr float sill = .784f;
    for (int panel = 0; panel < 4; ++panel) {
        loft(g,side,panel == 0 || panel == 3 ? 6 : 21,18,paint,[&](float u,float v) {
            float t = v*sill;
            float x0 = edge(panel-1,t) + (panel ? .0035f : 0);
            float x1 = edge(panel,t) - (panel < 3 ? .0035f : 0);
            return flank(lerp(x0,x1,u),t);
        });
    }
    for (int door = 0; door < 3; ++door) {
        for (float seam : {-1.f,1.f}) {
            loft(g,side,2,18,paint,[=](float u,float v) {
                float t = v*sill;
                V3 p = flank(shutLine(door,t)+seam*(.0035f-.002f*u),t);
                p.y -= .003f*u*u;
                return p;
            },seam > 0);
        }
        loft(g,side,1,18,seal,[=](float u,float v) {
            float t = v*sill;
            V3 p = flank(shutLine(door,t)+.003f*(u-.5f),t);
            p.y -= .003f;
            return p;
        });
        loft(g,side,1,9,seal,[=](float u,float v) {
            V3 p = crown(shutLine(door,0)+.003f*(u-.5f),2+v);
            p.y += .0013f*v;
            p.z += .0013f;
            return p;
        });
    }

    // A separate folded sill follows the battery tray, with a bright kick at the rear.
    auto rocker = [=](float u,float v) {
        float x = lerp(a,b,u);
        V3 p = flank(x,lerp(sill,1.f,v));
        p.y += .029f*std::sin(Pi*v)*smooth(a,a+.18f,x)*smooth(b,b-.18f,x);
        return p;
    };
    loft(g,side,52,1,seal,[&](float u,float v){return rocker(u,v*.034f);});
    loft(g,side,52,7,paint,[&](float u,float v){return rocker(u,.034f+v*.63f);});
    loft(g,side,52,4,graphite,[&](float u,float v){return rocker(u,.664f+v*.336f);});
    loft(g,side,48,1,bright,[&](float u,float v) {
        return rocker(lerp(.04f,.965f,u),.67f-.28f*smooth(.21f,0,u)+v*.041f)+V3{0,.002f,0};
    });

    for (float center : {-.866f,-.129f}) {
        auto handle = [=](float u,float v,float size,float depth) {
            float x = center + size*(u-.5f);
            float t = .116f+.017f*(u-.5f)+(v-.5f)*(.24f*size)*(.4f+.6f*std::sin(Pi*u));
            V3 p = flank(x,t);
            p.y += depth;
            return p;
        };
        loft(g,side,16,2,shadow,[&](float u,float v){return handle(u,v,.178f,.0018f);});
        loft(g,side,16,4,bright,[&](float u,float v){
            return handle(u,v,.152f,.003f+.003f*std::sin(Pi*v));});
    }
}

void lowerBody(Geo g,float side,Mat paint,const Spec& s) {
    float axle = s.wheelbase*.5f;
    wheelOpening(g,side,paint,-axle,s.rearRadius,rearCut);
    wheelOpening(g,side,paint, axle,s.frontRadius,frontCut);
    float a = -axle+rearCut, b = axle-frontCut;
    coachDoors(g,side,paint,a,b);
    undertray(g,side,a,b,52);
    for (bool front : {false,true}) {
        float start = front ? axle+frontCut : rear;
        float finish = front ? nose : -axle-rearCut;
        auto corner = [=](float u,float v){return flank(lerp(start,finish,u),v);};
        auto split = [&](float u) {return front ? .86f : .73f+.13f*smooth(0,.94f,u);};
        loft(g,side,18,16,paint,[&](float u,float v){return corner(u,split(u)*v);});
        loft(g,side,18,5,graphite,[&](float u,float v){return corner(u,lerp(split(u),1.f,v));});
        undertray(g,side,start,finish,18);
    }
    loft(g,side,1,1,shadow,[](float u,float v){
        return V3{lerp(sweep(rear,1),sweep(nose,1),u),v*liner,bottom};
    },true);
}

// Stretch a transverse section down to the tray. At the corner the last
// column becomes the flank itself, so the bumper rolls right into the quarter.
V3 endPanel(bool front, float u, float t) {
    float x = front ? nose : rear;
    // Draw in the upper corners of the radiator aperture.
    if (front) u -= .126f*smooth(.34f,.56f,t)*smooth(.84f,.56f,t)*smooth(0,1,u)*smooth(2,1,u);
    V3 p = crown(x,u);
    float k = p.y/heightAt(x,5);
    float offset;
    if (front) {
        offset = .070f*(1-std::pow(1-sat(t/.35f),3.f)) - .040f*smooth(.38f,.62f,t)
               + .012f*smooth(.79f,.87f,t) - .091f*smooth(.88f,1,t);
    } else {
        offset = -.032f*smooth(0,.034f,t) + .055f*smooth(.034f,.106f,t)
               - .039f*smooth(.27f,.47f,t) + .034f*smooth(.47f,.71f,t)
               + .110f*smooth(.77f,1,t);
    }
    if (!front) {
        float pocket = smooth(.29f,.406f,t)*smooth(.71f,.591f,t)*smooth(.61f,.275f,k);
        offset += .053f*pocket;
    }
    p.x += offset*(1-smooth(.84f,1,k));
    p.y += waist(x,t)*k*k*k*k;
    p.z = lerp(p.z,bottom,t);
    return p;
}

void bumper(Geo g,float side,bool front,Mat paint) {
    auto band = [&](float a,float b,int rows,Mat m,float start = 0) {
        for (int i = 0; i < 3; ++i) {
            if (i+1 <= start) continue;
            float p = std::max(float(i),start);
            loft(g,side,i == 0 ? 13 : 8,rows,m,[&](float u,float v) {
                return endPanel(front,lerp(p,float(i+1),u),lerp(a,b,v));
            },front);
        }
    };
    if (front) {
        band(0,.56f,10,paint);
        band(.56f,.82f,4,paint,1);
        band(.82f,.86f,2,paint);
        band(.86f,1,4,graphite);
    } else {
        band(0,.034f,3,paint);
        band(.034f,.106f,4,paint);
        band(.106f,.305f,4,paint);
        band(.305f,.73f,12,paint);
        band(.73f,.86f,4,graphite);
        band(.86f,1,4,seal);
    }
    // The return pinches down to a single point at the outboard corner.
    float seam = sweep(front ? nose : rear,1);
    auto rim = [&](int i) {
        V3 p = endPanel(front,3.f*i/36,1);
        p.y *= side;
        return p;
    };
    for (int i=0; i<36; ++i) {
        V3 a = rim(i), b = rim(i+1);
        V3 c{seam,b.y,bottom}, d{seam,a.y,bottom};
        if (front == (side < 0)) {
            g.tri(a,b,d,shadow);
            if (i < 35) g.tri(b,c,d,shadow);
        } else {
            g.tri(a,d,b,shadow);
            if (i < 35) g.tri(b,d,c,shadow);
        }
    }
}

void cooling(Geo g,float side) {
    auto duct = [](float u,float v,float depth) {
        V3 p = endPanel(true,u,lerp(.56f,.82f,v));
        return p+V3{-.096f*depth,-.037f*u*depth,(.5f-v)*-.021f*depth};
    };
    loft(g,side,16,2,seal,[&](float u,float v){return duct(u,v,1);},true);
    for (float t : {0.f,1.f}) {
        loft(g,side,16,2,trim,[&](float u,float v){return duct(u,t,v);},t==0);
    }
    loft(g,side,1,4,graphite,[&](float u,float v){return duct(1,v,u);});
    for (int i = 0; i < 15; ++i) {
        float a = (i+.10f)/15;
        for (float width : {0.f,.008f}) {
            loft(g,side,3,1,trim,[&](float u,float v) {
                return duct(a+width+.049f*v+.009f*u,v,.18f+.68f*u);
            },width>0);
        }
        loft(g,side,1,1,bright,[&](float u,float v) {
            return duct(a+.049f*v+.008f*u,v,.18f);
        },true);
    }
}

void headlamps(Geo g,float side) {
    auto socket = [](float u,float v,float depth) {
        float corner = smooth(.54f,1,u);
        float top = .094f-.042f*std::sin(Pi*u)+.079f*corner;
        float span = .046f+.147f*std::sin(Pi*u)+.214f*corner;
        float across = .544f+2.23f*u+.044f*v;
        V3 p = endPanel(true,across,top+span*v);
        return p+V3{depth,depth*corner,.002f};
    };
    loft(g,side,38,5,shadow,[&](float u,float v){return socket(u,v,.004f);},true);
    loft(g,side,38,1,bright,[&](float u,float v){return socket(u,v*.067f,.006f);},true);
    loft(g,side,38,1,lit(0xe1f5ff,7),[&](float u,float v) {
        float elbow = smooth(.66f,1,u);
        return socket(.016f+.961f*u,.124f+.60f*elbow+(.28f-.17f*elbow)*v,.009f);
    },true);
    for (int i = 0; i < 3; ++i) {
        float start = .168f+.126f*i;
        loft(g,side,6,3,steel(0xa6b6c2,.14f),[&](float u,float v) {
            return socket(start+u*.114f,.46f+.431f*v,.006f);
        },true);
        loft(g,side,6,2,lit(0xfff9e9,10),[&](float u,float v) {
            return socket(start+.009f+u*.096f,.516f+.274f*v,.010f);
        },true);
    }
}

float lightArc(float y) {
    float t = y/.865f;
    return .854f-.081f*t*t;
}

void tailLights(Geo g,float side) {
    auto bezel = [](float u,float v,float depth) {
        float y = u*(.884f-.013f*v);
        float z = lerp(lightArc(y)+.024f,.667f+.019f*u*u,v);
        return V3{-2.413f+depth,y,z};
    };
    loft(g,side,32,1,shadow,[&](float u,float v){return bezel(u,v,0);});
    for (float edge : {0.f,1.f}) {
        loft(g,side,32,1,graphite,[&](float u,float v){
            return bezel(u,edge,v*(.034f+.096f*u*u*u*u));
        },edge==0);
    }
    loft(g,side,10,4,graphite,[&](float u,float v){
        V3 p = bezel(1,v,u*.137f);
        p.y += .043f*std::sin(Pi*.5f*u);
        p.z += .028f*u*(v-.5f);
        return p;
    });
    loft(g,side,40,1,Mat{0x741925,.17f,.48f},[](float u,float v){
        float y = .873f*u;
        return V3{-2.416f,y,lightArc(y)+(.5f-v)*.044f};
    });
    loft(g,side,40,3,lit(0xff2634,3),[](float u,float v){
        float y = .865f*u;
        return V3{-2.420f-.002f*std::sin(Pi*v),y,lightArc(y)+(.5f-v)*.024f};
    });
    loft(g,side,13,2,Mat{0x711c26,.2f,.41f},[](float u,float v) {
        float angle = u*1.32f;
        return V3{-2.418f+.143f*(1-std::cos(angle)),.865f+.066f*std::sin(angle),
                  .773f-.034f*u+(.5f-v)*(.026f-.017f*u)};
    });
    for (bool stop : {true,false}) {
        float a = stop ? .525f : .365f, b = stop ? .843f : .472f;
        float height = stop ? .033f : .025f;
        auto optic = [&](float u,float v,float margin,float depth) {
            return V3{depth,lerp(a-margin,b+margin,u),.719f+(.5f-v)*(height+2*margin)};
        };
        loft(g,side,1,1,trim,[&](float u,float v){return optic(u,v,.004f,-2.416f);});
        loft(g,side,1,1,stop ? Mat{0x54212a,.16f,.37f} : steel(0x65737b,.19f),
             [&](float u,float v){return optic(u,v,0,-2.419f);});
    }
}

void batteryGuard(Geo g,float side) {
    for (int i = 0; i < 13; ++i) {
        float center = .035f + i*.073f;
        loft(g,side,3,8,trim,[=](float u,float v){
            V3 p = endPanel(false,center+.022f*(u-.5f),.748f+.247f*v);
            float rib = .023f*std::sin(Pi*u)*std::sin(Pi*v);
            return p-V3{rib+.001f,0,rib};
        });
    }
    loft(g,side,15,2,steel(0x982d31),[](float u,float v){
        return endPanel(false,1.07f+u*.986f,.754f+.043f*v)+V3{-.003f,0,0};
    });
}

void panelSeams(Geo g,float side) {
    // The hood cut turns in toward the lamps. Its back edge follows the cowl.
    loft(g,side,38,1,seal,[](float u,float v) {
        float across = .953f-.22f*smooth(0,1,u)+v*.005f;
        float x = lerp(1.305f-.123f*across*across,2.272f,u);
        return crown(x,across)+Up*.0016f;
    });
    loft(g,side,24,1,seal,[](float u,float v) {
        return crown(2.28f-.008f*u*u+.003f*v,u*.738f)+Up*.0017f;
    },true);
    loft(g,side,21,1,seal,[](float u,float v) {
        float across = .993f+.006f*v;
        return crown(lerp(-1.815f,rear,u),across)+Up*.0018f;
    });
    loft(g,side,19,1,seal,[](float u,float v) {
        return endPanel(false,.996f+.006f*v,.309f*u)+V3{-.002f,0,0};
    });
}

void mirror(Geo g,float side,Mat paint) {
    g.beam({.795f,side*.804f,.914f},{.748f,side*.967f,.977f},.039f,.028f,graphite);
    auto shell = [](float u,float v) {
        float a = Tau*u, b = lerp(-.37f,1.517f,v);
        float w = std::cos(a)*std::cos(b);
        return V3{.739f+.084f*std::sin(b)-.038f*w,
                  .994f+.119f*w,.991f+.052f*std::sin(a)*std::cos(b)+.012f*w};
    };
    loft(g,side,24,2,seal,[&](float u,float v){return shell(u,v*.18f);});
    loft(g,side,24,7,paint,[&](float u,float v){return shell(u,.18f+v*.82f);});
    for (float end : {0.f,1.f}) {
        V3 center = (shell(0,end)+shell(.5f,end))*.5f;
        for (int i=0; i<24; ++i) {
            V3 a = shell(i/24.f,end), b = shell((i+1)/24.f,end);
            a.y *= side;
            b.y *= side;
            if ((end == 0) != (side < 0)) std::swap(a,b);
            g.tri({center.x,center.y*side,center.z},a,b,end ? paint : steel(0x9cacb1,.12f));
        }
    }
}

} // namespace

void alba(Geo g,const Spec& s) {
    const Mat paint = lacquer(s.color);
    for (float side : {-1.f,1.f}) {
        greenhouse(g,side,paint);
        lowerBody(g,side,paint,s);
        bumper(g,side,true,paint);
        bumper(g,side,false,paint);
        cooling(g,side);
        headlamps(g,side);
        tailLights(g,side);
        batteryGuard(g,side);
        panelSeams(g,side);
        mirror(g,side,paint);
    }
    g.box({-2.390f,0,.531f},{.025f,.392f,.162f},trim);
    g.box({-2.404f,0,.531f},{.004f,.381f,.151f},shadow);
    g.text({-2.407f,0,.565f},{0,1,0},Up,"PORT SABLE",.029f,bright);
    g.text({-2.407f,0,.511f},{0,1,0},Up,"PS 02",.078f,Mat{0xe9dfc8},.76f);
    g.text({-2.417f,0,.742f},{0,1,0},Up,"A L B A",.056f,bright,.81f);
}

} // namespace night
