#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat seal = rubber(0x121619);
constexpr Mat graphite = lacquer(0x242b30);
constexpr Mat bright = steel(0xb9bcb8, .21f);
constexpr Mat champagne = steel(0xdccbad, .24f);
constexpr Mat titanium = steel(0x727d84,.25f);
constexpr Mat satin{0x20272e,.39f,.41f};
constexpr Mat shadow{0x101519, .26f, .37f};
constexpr Mat trim = steel(0x3e474c);
constexpr Mat lens = glass(0x1d252b,0);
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
        // Raise the ridge over each axle, letting it run out into the doors.
        float archRise = smooth(.63f,1.53f,std::abs(x))*smooth(2.29f,1.68f,std::abs(x));
        float crest = std::sin(Pi*(u-2));
        p.z += .021f*archRise*crest*crest;
    }
    p.x = sweep(x,p.y/beam);
    return p;
}

float waist(float x, float t) {
    float doors = smooth(-1.32f,-.62f,x)*smooth(1.38f,.71f,x);
    float scallop = smooth(-1.08f,-.46f,x)*smooth(1.06f,.50f,x);
    float crease = .28f+.12f*smooth(-1.08f,.83f,x);
    return .010f*std::sin(Pi*t) - (.030f+.041f*doors)*smooth(.12f,.78f,t)
        - .043f*scallop*smooth(crease-.05f,crease+.09f,t)*smooth(.76f,crease+.10f,t)
        + .009f*doors*smooth(.72f,.18f,t)*smooth(.06f,.16f,t)
        + .024f*doors*smooth(.77f,.93f,t) - .035f*smooth(.93f,1.f,t);
}

V3 flank(float x, float t) {
    return {sweep(x,1),heightAt(x,5)+waist(x,t),lerp(heightAt(x,4),bottom,t)};
}

// For a surface ordered with the body normal facing out, depth runs inward.
void ductReturn(Geo g,float side,int columns,int rows,Mat paint,const auto& throat) {
    auto lip = [&](float a,float b,Mat finish) {
        for (float edge : {0.f,1.f}) {
            loft(g,side,columns,1,finish,[&](float u,float v) {
                return throat(u,edge,lerp(a,b,v));
            },edge==1);
            loft(g,side,1,rows,finish,[&](float u,float v) {
                return throat(edge,v,lerp(a,b,u));
            },edge==1);
        }
    };
    lip(0,.11f,paint);
    lip(.11f,.18f,titanium);
    lip(.18f,1,satin);
    loft(g,side,columns,rows,seal,[&](float u,float v){return throat(u,v,1);});
}

void openBonnet(Geo g,Geo lid,float side,const auto& skin) {
    // Wrap the cowl, fender and nose in one continuous return on each half.
    auto band = [&](Geo out,Mat m,const auto& top,const auto& base,bool inward=true) {
        loft(out,side,32,1,m,[&](float u,float v) {
            return lerp(top(u,1),base(u,1),v);
        },inward);
        for (float end : {0.f,1.f}) {
            loft(out,side,1,23,m,[&](float u,float v) {
                return lerp(top(end,v),base(end,v),u);
            },inward==(end==1));
        }
    };
    // Deepen the inner pressing around the radiator exits and fold the edges.
    auto inner = [&](float u,float v) {
        float pocket = smooth(.06f,.19f,u)*smooth(.63f,.49f,u)*smooth(1,.86f,v);
        return skin(u,v)-Up*(.016f+.049f*pocket);
    };
    band(lid,trim,skin,inner,false);
    loft(lid,side,32,23,shadow,inner,true);
    for (float span : {.18f,.78f}) {
        loft(lid,side,24,4,satin,[&](float u,float v) {
            float t = .06f+.88f*u;
            return inner(t,span*(1-.48f*u*u)+.074f*v)-Up*(.013f*std::sin(Pi*v)*std::sin(Pi*u));
        },true);
    }

    // Keep the shoulders above the wheel tubs, then taper the bin inboard.
    auto shoulder = [](float u,float v) {
        float x = lerp(1.40f,2.17f,u);
        float rise = .051f*smooth(1.85f,1.59f,x)*smooth(1.36f,1.51f,x);
        return V3{x,.406f*v,heightAt(x,1)-.056f+rise*v*v};
    };
    auto rim = [&](float u,float v) {
        return shoulder(u,v)+V3{.024f*(1-2*u),-.024f*v,-.017f};
    };
    auto floor = [](float u,float v) {return V3{lerp(1.48f,2.09f,u),.326f*v,.476f};};
    band(g,satin,skin,shoulder);
    band(g,trim,shoulder,rim);
    band(g,shadow,rim,floor);
    loft(g,side,1,1,seal,floor);
    for (int i=0;i<4;++i)
        g.box({1.785f,side*(.044f+.084f*i),.479f},{.53f,.024f,.012f},satin);
    V3 mount{1.326f,side*.53f,.871f};
    g.tube(mount-Up*.023f,mount+Up*.009f,.046f,trim,16);
    g.tube(mount+Up*.009f,mount+Up*.014f,.03f,seal,16);
    g.tube(mount+Up*.014f,mount+Up*.018f,.016f,champagne,6);
    g.beam(mount,{1.392f,side*.225f,.831f},.036f,.021f,titanium);
}

void bonnet(Geo g,float side,Mat paint,Mesh* loose) {
    // A pressed ridge dies out at the cowl and the nose. Cut the shut line
    // into the same surface so its floor never disappears under a curved panel.
    auto panel = [&](int rows,Mat m,V2 left,V2 rightEdge,float da,float db,bool vent=false) {
        Geo lid = vent && loose ? Geo{*loose} : g;
        // The outer edges are fixed. Only the columns of the gap follow the ridge.
        auto across = [&](float edge,float v) {
            V2 column = lerp(left,rightEdge,v);
            return column.x+edge*column.y;
        };
        auto skin = [&](float u,float v) {
            float edge = .95f-.22f*smooth(0,1,u);
            float y = across(edge,v);
            float x = lerp(1.305f-.123f*y*y,2.28f-.008f*y*y,u);
            float roll = smooth(edge-.32f,edge-.045f,y)*smooth(1,edge,y);
            float channel = smooth(.035f,.29f,y)*smooth(edge-.05f,edge-.32f,y);
            return crown(x,y)+Up*((.025f*roll-.019f*channel)*std::sin(Pi*u)-lerp(da,db,v));
        };
        // Each radiator exit cuts a swept slot through the hood. Carry its
        // outer stations through the shut line so the panel edges match.
        auto hood = [&](float u,float v) {
            float rake = vent ? smooth(.14f,.93f,v) : 1.f;
            float start = .42f-.22f*rake;
            float finish = .49f-.103f*rake;
            float along = u < 0 ? start*(1+u) :
                          u > 1 ? lerp(finish,1.f,u-1) : lerp(start,finish,u);
            return skin(along,v);
        };
        for (int section = -1; section <= 1; ++section) {
            auto patch = [&](float a,float b,int count) {
                loft(lid,side,section < 0 ? 10 : section > 0 ? 16 : 5,count,m,
                     [&](float u,float v){return hood(section+u,lerp(a,b,v));});
            };
            if (!vent) {
                patch(0,1,rows);
                continue;
            }
            patch(0,.22f,5);
            if (section != 0) patch(.22f,.86f,14);
            patch(.86f,1,4);
        }
        if (vent) {
            auto throat = [&](float u,float v,float d) {
                float inset = .064f*smooth(0,.24f,d)+.036f*d;
                V3 p = hood(lerp(inset,1-inset,u),.22f+.64f*v+(.5f-v)*.055f*d);
                return p+V3{.018f*d,0,-.052f*d};
            };
            ductReturn(lid,side,5,14,paint,throat);
            // The rolled leading edge sits slightly below the opening.
            for (float station : {.22f,.55f}) {
                loft(lid,side,4,14,graphite,[&](float u,float v) {
                    return throat(station+.24f*u,v,.63f-.40f*std::sin(u*Pi*.5f));
                });
                loft(lid,side,2,14,titanium,[&](float u,float v) {
                    return throat(station+.24f+.035f*u,v,.23f+.13f*u*u);
                });
            }
            if (loose) openBonnet(g,lid,side,skin);
        }
        // Roll the seam forward across the leading edge into the bumper.
        auto apron = [&](float start,float finish,float d0,float d1,Mat finishMat) {
            loft(g,side,1,rows,finishMat,[&](float u,float v) {
                float y = across(.73f,v);
                float x = 2.28f-.008f*y*y;
                float recess = .003f*smooth(.736f,.7325f,y);
                float depth = start==0 ? lerp(lerp(da,db,v),recess,u) : recess*lerp(d0,d1,u);
                return crown(x+lerp(start,finish,u),y)-Up*depth;
            });
        };
        bool cut = left.x < .0025f;
        apron(0,.002f,0,1,paint);
        apron(.002f,.005f,1,1,cut ? seal : paint);
        apron(.005f,.008f,1,0,paint);
        loft(g,side,3,rows,paint,[&](float u,float v) {
            float y = across(.73f,v);
            return crown(lerp(2.288f-.008f*y*y,nose,u),y);
        });
    };
    panel(23,paint,{0,0},{-.006f,1},0,0,true);
    panel(1,paint,{-.006f,1},{-.0025f,1},0,.003f);
    panel(1,seal,{-.0025f,1},{.0025f,1},.003f,.003f);
    panel(1,paint,{.0025f,1},{.006f,1},.003f,0);
    panel(4,paint,{.006f,1},{1,0},0,0);
}

// Follow the same pressed rails from the deck, around the inset backlight
// and along the roof. Stations 0 and 1 are the two edges of the glass.
void fastback(Geo g,float side,Mat paint) {
    auto skin = [](float station,float across) {
        float q = across*across;
        float foot = -1.89f+.207f*q, header = -.925f+.070f*q;
        float x = station < 0 ? lerp(rear,foot,station+1) :
                  station < 1 ? lerp(foot,header,station) : lerp(header,.455f-.054f*q,station-1);
        V3 p = crown(x,across);
        float spine = .78f+.105f*smooth(0,1,station);
        float roll = smooth(spine-.29f,spine,across)*smooth(1,spine,across);
        float rise = .026f*smooth(-1,-.44f,station)*smooth(.54f,-.21f,station);
        float scoop = .012f*smooth(-1,-.65f,station)*smooth(.04f,-.32f,station);
        p.z += rise*roll - scoop*smooth(.72f,.31f,across);
        return p;
    };
    auto span = [&](float a,float b,int steps,Mat finish,float from,float to) {
        auto point = [=](float u,float v) {
            float t = lerp(a,b,u);
            float edge = .841f-.122f*smooth(.47f,0,t)-.042f*smooth(.14f,0,t)
                               -.036f*smooth(.88f,1,t)+.067f*smooth(1,1.7f,t);
            float y = v <= 1 ? edge*v : v <= 4 ? edge+.023f*(v-1) :
                      v <= 5 ? lerp(edge+.069f,.994f,v-4) : .994f+.006f*(v-5);
            float recess = lerp(from,to,u)*sat(3-v);
            float rail = .009f*sat(v-3)*sat(5-v)*smooth(-.72f,0,t)*smooth(2,1.74f,t);
            return skin(t,y)+Up*(rail-recess);
        };
        loft(g,side,steps,10,finish,point);
        bool deck = b <= 0;
        for (int band = 1; band <= 4; ++band) {
            Mat m = deck || band == 4 ? paint : band == 1 ? graphite : band == 2 ? seal : champagne;
            loft(g,side,steps,band == 4 ? 3 : 1,m,[&](float u,float v){return point(u,band+v);});
        }
        loft(g,side,steps,1,b <= 1 ? seal : paint,[&](float u,float v){return point(u,5+v);});
    };

    span(-1,0,14,paint,0,0);
    span(0,.024f,1,seal,0,.010f);
    span(.024f,.09f,2,graphite,.010f,.007f);
    // The heater conductors replace strips of glass, keeping them flush even
    // at grazing angles and leaving a continuous reflection across the pane.
    constexpr Mat smoked = glass(0x13191d,0);
    constexpr Mat heater{0x514945,.19f,.53f,0,Surface::Glass};
    float start = .09f;
    for (int i=1;i<=6;++i) {
        float wire = .09f+i*.116f;
        span(start,wire,2,smoked,.007f,.007f);
        span(wire,wire+.005f,1,heater,.007f,.007f);
        start = wire+.005f;
    }
    span(start,.902f,3,smoked,.007f,.007f);
    span(.902f,.956f,2,graphite,.007f,.009f);
    span(.956f,.979f,1,seal,.009f,-.008f);
    span(.979f,1,1,trim,-.008f,-.013f);
    span(1,1.12f,4,graphite,-.013f,0);
    span(1.12f,2,21,graphite,0,0);
}

// The outboard ends of the foil roll forward into the haunches. Keep the
// middle open from the backlight to the upturned lip, above the red arch.
void deckFoil(Geo g,float side,Mat paint) {
    auto foil = [](float u,float v,float h) {
        float q = v*v, tip = q*q*q;
        float chord = .185f+.115f*tip;
        float x = -2.431f+.024f*q+.158f*tip+chord*u;
        float z = 1.031f-.038f*q-.152f*tip-.039f*u+.009f*u*u;
        return V3{x,.866f*v,z+h*(1+.64f*tip)};
    };
    auto skin = [&](V2 a,V2 b,float camber,int rows,Mat center,Mat outer,bool underside=false) {
        auto span = [&](float start,float finish,int columns,Mat finishMat) {
            loft(g,side,rows,columns,finishMat,[&](float u,float v) {
                V2 profile = lerp(a,b,u);
                return foil(profile.x,lerp(start,finish,v),profile.y+camber*std::sin(Pi*u));
            },underside);
        };
        span(0,.74f,22,center);
        span(.74f,1,16,outer);
    };
    constexpr V2 lip{0,0}, ridge{.048f,.005f}, shoulder{.89f,.002f};
    constexpr V2 front{1,-.010f}, base{.88f,-.025f}, back{.024f,-.017f};
    skin(lip,ridge,.001f,2,champagne,champagne);
    skin(ridge,shoulder,.009f,8,graphite,paint);
    skin(shoulder,front,.003f,4,graphite,paint);
    skin(base,front,-.004f,4,satin,satin,true);
    skin(back,base,-.005f,6,satin,satin,true);
    skin(back,lip,0,2,titanium,titanium);
}

void greenhouse(Geo g, float side, Mat paint, Mesh* hood) {
    fastback(g,side,paint);
    deckFoil(g,side,paint);
    auto span = [&](float a, float b, int steps, Mat m) {
        loft(g,side,steps,12,m,[=](float u,float v) {
            float x = lerp(a,b,u);
            float setback = .054f + .069f*smooth(.455f,1.25f,x);
            return crown(x-setback*v*v,v);
        });
    };
    span(.455f,.474f,1,seal);
    span(.474f,1.282f,20,lens);
    span(1.282f,1.305f,1,seal);
    bonnet(g,side,paint,hood);

    // The roof rail and belt molding roll into the same recessed glazing.
    // Use the window's swept coordinates at both ends of each pillar.
    auto windows = [&](float a, float b, int steps, Mat m) {
        auto section = [&](float x,float v,V2 offset) {
            float flow = smooth(-2.16f,-1.81f,x)*smooth(-.98f,-1.81f,x);
            float pillar = smooth(.68f,1.18f,x)*smooth(1.60f,1.18f,x);
            V3 p = crown(x + (.279f*flow-.111f*pillar)*v*v,1+v);
            float fade = smooth(-1.814f,-1.54f,x)*smooth(1.182f,1.11f,x);
            return p+V3{0,offset.x,offset.y}*fade;
        };
        if (a >= 1.182f || b <= -1.814f) {
            loft(g,side,steps,8,m,[&](float u,float v){return section(lerp(a,b,u),v,{});});
            return;
        }
        auto band = [&](float top,float base,V2 from,V2 to,Mat finish,int rows=1) {
            loft(g,side,steps,rows,finish,[&](float u,float v) {
                return section(lerp(a,b,u),lerp(top,base,v),lerp(from,to,v));
            });
        };
        constexpr V2 ridge{.004f,.005f}, bead{.006f,.002f}, rebate{-.008f,0};
        band(0,.037f,{},ridge,graphite);
        band(.037f,.064f,ridge,bead,champagne);
        band(.064f,.09f,bead,rebate,seal);
        band(.09f,.925f,rebate,rebate,m,7);
        band(.925f,.95f,rebate,bead,seal);
        band(.95f,.99f,bead,ridge,bright);
        band(.99f,1,ridge,{},trim);
    };
    windows(rear,-1.814f,18,paint);
    windows(-1.814f,-1.54f,6,paint);
    windows(-1.54f,-1.505f,2,seal);
    windows(-1.505f,-.329f,29,lens);
    windows(-.329f,-.277f,2,graphite);
    windows(-.277f,1.11f,32,lens);
    windows(1.11f,1.15f,2,seal);
    windows(1.15f,1.182f,2,graphite);
    windows(1.182f,nose,30,paint);

    loft(g,side,120,8,paint,[](float u,float v){return crown(lerp(rear,nose,u),2+v);});
    loft(g,side,16,1,trim,[](float u,float v) {
        return crown(1.305f-.123f*u*u-(.008f+.005f*v),u)+Up*.002f;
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

    // The sill tucks behind the door before rolling out into a low blade.
    // Bring both ends flush with the wheelhouses, with a kick at the rear.
    auto rocker = [&](float start,float end,float from,float to,Mat m,int rows) {
        loft(g,side,52,rows,m,[&](float u,float v) {
            float x = lerp(a,b,u);
            float fold = .71f-.35f*smooth(.30f,0,u)-.12f*smooth(.74f,1,u);
            float h = lerp(start,end,v);
            float t = h < 1 ? h*fold : lerp(fold,1.f,h-1);
            V3 p = flank(x,lerp(sill,1.f,t));
            p.y += lerp(from,to,v)*smooth(0,.085f,u)*smooth(1,.91f,u);
            return p;
        });
    };
    rocker(0,.06f,0,-.003f,seal,1);
    rocker(.06f,.39f,-.003f,.016f,paint,3);
    rocker(.39f,.49f,.016f,-.010f,trim,1);
    rocker(.49f,.84f,-.010f,-.013f,satin,3);
    rocker(.84f,1,-.013f,.047f,graphite,2);
    rocker(1,1.15f,.047f,.050f,champagne,2);
    rocker(1.15f,1.64f,.050f,.037f,graphite,3);
    rocker(1.64f,2,.037f,0,seal,2);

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

// The hatch narrows between the lamps and the ends of the battery guard.
float hatchEdge(float t) {
    return .675f-.186f*smooth(.304f,.746f,t);
}

// Stretch a transverse section down to the tray. At the corner the last
// column becomes the flank itself, so the bumper rolls right into the quarter.
V3 endPanel(bool front, float u, float t) {
    float x = front ? nose : rear;
    // Draw in the upper corners of the radiator aperture.
    if (front) {
        // The two curtain inlets narrow toward the center grille.
        t += .094f*smooth(.46f,.56f,t)*smooth(.82f,.56f,t)
           * smooth(1.25f,1.5f,u)*smooth(2.5f,1.5f,u);
        u -= .126f*smooth(.34f,.56f,t)*smooth(.84f,.56f,t)*smooth(0,1,u)*smooth(2,1,u);
    }
    V3 p = crown(x,u);
    float k = p.y/heightAt(x,5);
    float offset;
    if (front) {
        offset = .070f*(1-std::pow(1-sat(t/.35f),3.f)) - .040f*smooth(.38f,.62f,t)
               + .012f*smooth(.79f,.87f,t) - .091f*smooth(.88f,1,t);
    } else {
        // Sweep the top edge of the valance up around the reflector pockets.
        float wing = smooth(.36f,.86f,k);
        float cut = .674f-.166f*wing+.222f*smooth(.86f,1,k);
        float row = t;
        if (t > .305f && t < .86f)
            t = t <= .73f ? lerp(.305f,cut,(t-.305f)/.425f) : lerp(cut,.86f,(t-.73f)/.13f);
        float pocket = smooth(.328f,.406f,t)*smooth(.673f,.61f,t)
                     * smooth(hatchEdge(row)-.018f,hatchEdge(row)-.161f,u);
        offset = -.032f*smooth(0,.034f,t) + .055f*smooth(.034f,.106f,t)
               - .036f*smooth(.29f,.45f,t) + .014f*smooth(.47f,.68f,t)
               + .063f*pocket + .101f*smooth(.82f,1,t);
        float reveal = smooth(.719f,.754f,row)*smooth(.889f,.834f,row);
        offset += (.024f+.035f*wing)*reveal;
        // Sink the lamp bed under the turned-up lip. The plate pocket begins
        // below the lower bezel, leaving a narrow pearl step between the two.
        offset += .029f*smooth(.034f,.085f,t)*smooth(.415f,.33f,t);
    }
    p.x += offset*(1-smooth(.84f,1,k));
    p.y += waist(x,t)*k*k*k*k;
    p.z = lerp(p.z,bottom,t);
    return p;
}

// The first five columns run from the hatch shut line to the shoulder.
// The next eight continue across the quarter towards the lamp return.
void quarterOutlet(Geo g,float side,Mat paint) {
    auto skin = [](float col,float row) {
        float tip = smooth(6,2,col)*smooth(0,2,col);
        float cut = smooth(0,5,row)*smooth(13,10,row);
        float t = lerp(.305f,.73f,(row+cut*(.36f+(7.5f-row)*.65f)*tip)/13);
        float u = col < 5 ? lerp(.008f+hatchEdge(t),1.f,col/5) : 1+(col-5)/8;
        return endPanel(false,u,t);
    };
    auto panel = [&](int left,int top,int width,int height) {
        loft(g,side,width,height,paint,[&](float u,float v) {
            return skin(left+width*u,top+height*v);
        });
    };
    panel(0,0,13,5);
    panel(0,5,2,5);
    panel(0,10,13,3);
    auto throat = [&](float u,float v,float d) {
        float bevel = .18f*smooth(0,.18f,d)+.28f*d;
        V3 p = skin(2+11*u+(.5f-u)*bevel,5+5*v+(.5f-v)*bevel);
        return p+V3{.059f*d,-.018f*d*u,0};
    };
    ductReturn(g,side,11,5,paint,throat);
    // A single swept turning vane with a polished edge and a dark underside.
    auto blade = [&](float a,float b,float start,float end,Mat m) {
        loft(g,side,11,2,m,[&](float u,float v) {
            float h = lerp(a,b,v)-.12f*std::sin(Pi*u);
            return throat(u,h,lerp(start,end,v));
        });
    };
    blade(.36f,.47f,.90f,.24f,graphite);
    blade(.47f,.58f,.24f,.21f,champagne);
    blade(.58f,.74f,.21f,.87f,trim);
}

void bumper(Geo g,float side,bool front,Mat paint) {
    auto band = [&](float a,float b,int rows,Mat m,bool hatch = false) {
        if (!front) {
            // Keep the same columns above and below the liftgate so the
            // weather seal and both returns meet the adjacent panels exactly.
            auto panel = [&](int steps,V2 left,V2 rightEdge,float da=0,float db=0,bool gap=false) {
                loft(g,side,steps,rows,hatch && gap ? seal : m,[&](float u,float v) {
                    float t = lerp(a,b,v);
                    V2 column = lerp(left,rightEdge,u);
                    V3 p = endPanel(false,column.x+column.y*hatchEdge(t),t);
                    if (hatch) p.x += lerp(da,db,u)*smooth(0,.08f,v)*smooth(1,.92f,v);
                    return p;
                });
            };
            panel(8,{0,0},{-.008f,1});
            panel(1,{-.008f,1},{-.003f,1},0,.004f);
            panel(1,{-.003f,1},{.003f,1},.004f,.004f,true);
            panel(1,{.003f,1},{.008f,1},.004f,0);
            if (hatch) {
                quarterOutlet(g,side,paint);
                loft(g,side,8,rows,m,[&](float u,float v) {
                    return endPanel(false,2+u,lerp(a,b,v));
                });
                return;
            }
            panel(5,{.008f,1},{1,0});
        }
        for (int i = front ? 0 : 1; i < 3; ++i) {
            loft(g,side,i == 0 ? 13 : 8,rows,m,[&](float u,float v) {
                return endPanel(front,i+u,lerp(a,b,v));
            },front);
        }
    };
    if (front) {
        band(0,.46f,9,paint);
        band(.46f,.56f,3,paint);
        for (float start : {1.f,2.5f}) {
            loft(g,side,4,4,paint,[=](float u,float v) {
                return endPanel(true,start+.5f*u,lerp(.56f,.82f,v));
            },true);
        }
        band(.82f,.86f,2,paint);
        // Carry the undertray forward below the cooling fins. The shelves
        // widen under the air curtains and return flush at the wheel faces.
        auto splitter = [&](float a,float b,float from,float to,Mat m) {
            loft(g,side,42,2,m,[&](float u,float v) {
                V3 p = endPanel(true,3*u,lerp(a,b,v));
                float corner = smooth(.39f,.89f,p.y);
                float lip = lerp(from,to,v)*smooth(1,.82f,u);
                p.x += (.021f+.049f*corner)*lip;
                p.y += .021f*corner*lip;
                p.z += .011f*corner*lip;
                return p;
            },true);
        };
        splitter(.86f,.904f,0,.06f,satin);
        splitter(.904f,.929f,.06f,1,graphite);
        splitter(.929f,.946f,1,1.08f,champagne);
        splitter(.946f,.981f,1.08f,.94f,satin);
        splitter(.981f,1,.94f,0,seal);
    } else {
        band(0,.034f,3,paint);
        band(.034f,.106f,4,paint);
        band(.106f,.305f,4,paint);
        band(.305f,.73f,13,paint,true);
        band(.73f,.739f,1,trim);
        band(.739f,.748f,1,champagne);
        band(.748f,.762f,1,graphite);
        band(.762f,.86f,3,shadow);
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

// Use the bumper's edge samples for the mouth and fold that perimeter
// inward. Return the satin chamfer to a dark throat behind the vanes.
void intake(Geo g,float side,bool curtain) {
    auto duct = [=](float u,float v,float depth) {
        V3 p = endPanel(true,curtain ? 1.5f+u : u,lerp(.56f,.82f,v));
        V3 draw = curtain ? V3{-.052f,-.026f-.018f*u,0} : V3{-.096f,-.037f*u,0};
        float fold = .49f*smooth(0,.12f,depth)+.51f*depth;
        p.z += (.5f-v)*.027f*fold;
        p.y -= (curtain ? u-.5f : u)*.009f*fold;
        return p+draw*depth;
    };
    int columns = curtain ? 8 : 13;
    loft(g,side,columns,4,seal,[&](float u,float v){return duct(u,v,1);},true);
    auto rim = [&](float start,float finish,Mat m) {
        for (float edge : {0.f,1.f}) {
            loft(g,side,columns,1,m,[&](float u,float v) {
                return duct(u,edge,lerp(start,finish,v));
            },edge==0);
            if (edge == 0 && !curtain) continue;
            loft(g,side,1,4,m,[&](float u,float v) {
                return duct(edge,v,lerp(start,finish,u));
            },edge==0);
        }
    };
    rim(0,.12f,trim);
    rim(.12f,.18f,bright);
    rim(.18f,1,shadow);
    if (curtain) {
        for (float level : {.32f,.66f}) {
            auto blade = [&](float u,float v,float depth) {
                float h = level+.058f*v-.068f*depth+.036f*std::sin(Pi*u);
                return duct(u,h,.21f+.63f*depth);
            };
            for (float edge : {0.f,1.f}) {
                loft(g,side,8,1,graphite,[&](float u,float v){return blade(u,edge,v);},edge==1);
            }
            loft(g,side,8,1,champagne,[&](float u,float v){return blade(u,v,0);},true);
        }
        return;
    }

    // Two setback radiator rails support the swept cooling blades.
    for (float h : {.29f,.68f}) {
        loft(g,side,13,2,trim,[&](float u,float v) {
            return duct(u,h+v*.049f,1.f-.132f*std::sin(Pi*v));
        },true);
    }
    for (int i=0;i<15;++i) {
        float start = (i+.09f)/15;
        auto fin = [=](float v,float depth){return start+.041f*v+.007f*depth;};
        for (float width : {0.f,.009f}) {
            loft(g,side,2,4,trim,[&](float u,float v) {
                return duct(fin(v,u)+width,v,.22f+.70f*u);
            },width>0);
        }
        loft(g,side,2,4,bright,[&](float u,float v) {
            return duct(fin(v,0)+.009f*u,v,.22f-.02f*std::sin(Pi*u));
        },true);
    }
    // Carry the air curtain's folded edge up the outer ends of the grille.
    // The return seats behind the leading edges of the vertical fins.
    auto wing = [&](float a,float b,float from,float to,Mat m) {
        loft(g,side,20,1,m,[&](float u,float v) {
            float h = .684f-.384f*smooth(.30f,1,u);
            return duct(u,h+lerp(a,b,v),lerp(from,to,v));
        },true);
    };
    wing(-.091f,0,.46f,.096f,graphite);
    wing(0,.054f,.096f,.114f,champagne);
    wing(.054f,.096f,.114f,.43f,trim);
}

void headlamps(Geo g,float side) {
    // A slim light guide joins the inner corners across the closed nose.
    // Recess its cool core between a polished brow and a smoked return.
    auto bridge = [&](float a,float b,float from,float to,Mat m) {
        loft(g,side,22,2,m,[&](float u,float v) {
            float t = lerp(a,b,v);
            float center = .086f+.022f*u*u;
            float spread = .035f-.013f*u*u;
            V3 p = endPanel(true,(.558f+.022f*t)*u,center+spread*t);
            return p+V3{lerp(from,to,v),0,.002f};
        },true);
    };
    bridge(-1,-.71f,-.002f,.008f,titanium);
    bridge(-.71f,-.32f,.008f,.005f,graphite);
    bridge(-.32f,.26f,.005f,.007f,lit(0xbedfff,3.2f));
    bridge(.26f,.85f,.007f,.006f,shadow);
    bridge(.85f,1,.006f,-.003f,trim);
    auto socket = [](float u,float v,float depth) {
        float corner = smooth(.54f,1,u);
        float top = .094f-.052f*std::sin(Pi*u)+.071f*corner;
        float span = .046f+.196f*std::sin(Pi*u)+.187f*corner;
        float across = .544f+2.23f*u+.044f*v;
        V3 p = endPanel(true,across,top+span*v);
        return p+V3{depth,depth*corner,.002f};
    };
    // The polished brow and the lower reveal both return into the pearl skin.
    for (float edge : {0.f,1.f}) {
        loft(g,side,38,1,trim,[&](float u,float v) {
            return socket(u,edge,lerp(-.004f,.006f,v));
        },edge==0);
        loft(g,side,1,5,trim,[&](float u,float v) {
            return socket(edge,v,lerp(-.004f,.006f,u));
        },edge==0);
    }
    auto strip = [&](float a,float b,Mat m,float start,float end) {
        loft(g,side,38,1,m,[&](float u,float v) {
            return socket(u,lerp(a,b,v),lerp(start,end,v));
        },true);
    };
    strip(0,.064f,bright,.006f,.010f);
    strip(.064f,.105f,trim,.010f,.004f);
    loft(g,side,38,4,shadow,[&](float u,float v){return socket(u,.105f+.80f*v,.004f);},true);
    strip(.905f,.96f,trim,.004f,.008f);
    strip(.96f,1,bright,.008f,.006f);
    loft(g,side,38,2,lit(0xe1f5ff,5),[&](float u,float v) {
        float elbow = smooth(.66f,1,u);
        return socket(.016f+.961f*u,.124f+.60f*elbow+(.204f-.094f*elbow)*v,
                      .009f+.002f*std::sin(Pi*v));
    },true);
    // The nose sections get much shorter at the wing. Space the lenses
    // across the two sections so the inner optic doesn't dwarf its neighbours.
    constexpr float bounds[][2] = {{.145f,.197f},{.218f,.382f},{.415f,.602f}};
    for (int i=0;i<3;++i) {
        auto cell = [&](float u,float v,float inset,float depth) {
            float radius = .095f*(1-std::sin(Pi*v));
            float t = lerp(inset+radius,1-inset-radius,u);
            float h = (.52f-.057f*i)*(1-2*inset);
            return socket(lerp(bounds[i][0],bounds[i][1],t),.617f+h*(v-.5f),depth);
        };
        for (float edge : {0.f,1.f}) {
            loft(g,side,5,1,bright,[&](float u,float v) {
                return cell(u,edge,.145f*v,.005f+.007f*v);
            },edge==0);
            loft(g,side,1,4,trim,[&](float u,float v) {
                return cell(edge,v,.145f*u,.005f+.007f*u);
            },edge==0);
        }
        loft(g,side,5,4,lit(0xfff9e9,6),[&](float u,float v) {
            return cell(u,v,.145f,.012f+.004f*std::sin(Pi*u)*std::sin(Pi*v));
        },true);
    }
    // The prism faces catch progressively less light down the outer lens.
    for (int i=0;i<8;++i) {
        float start = .753f+i*.029f;
        auto facet = [&](float u,float v) {
            float t = start+.014f*u+.009f*v;
            float elbow = smooth(.66f,1,t);
            float h = lerp(.144f,.075f+.60f*elbow,v);
            return socket(t,h,.005f+.003f*std::sin(Pi*u));
        };
        loft(g,side,1,3,steel(0x728795,.17f),[&](float u,float v){return facet(.5f*u,v);},true);
        loft(g,side,1,3,Mat{0xa4deff,.19f,.35f,1.f-.085f*i},[&](float u,float v) {
            return facet(.5f+.5f*u,v);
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
    auto wrap = [&](float u,float v,float t) {
        float angle = t*Pi*.5f;
        float curve = u*u*u*u;
        V3 p = bezel(u,v,(.084f+.11f*curve)*(1-std::cos(angle)));
        p.y += .046f*curve*u*std::sin(angle);
        p.z += .032f*curve*t*(v-.5f);
        return p;
    };
    loft(g,side,32,1,shadow,[&](float u,float v){return bezel(u,v,0);});
    for (float edge : {0.f,1.f}) {
        loft(g,side,32,4,graphite,[&](float u,float v){
            return wrap(u,edge,v);
        },edge==0);
    }
    loft(g,side,8,4,graphite,[&](float u,float v){return wrap(1,v,u);});

    // A continuous forged ledge below the optics turns down at its tip.
    auto ledge = [&](float u,float v,float depth) {
        V3 p = bezel(.991f*u,1,-depth);
        p.z += .012f-.008f*v-.005f*smooth(.89f,1,u);
        return p;
    };
    loft(g,side,32,1,bright,[&](float u,float v){return ledge(u,v,.002f+.003f*v);});
    loft(g,side,32,1,trim,[&](float u,float v){return ledge(u,1,.005f*(1-v));});
    loft(g,side,40,1,Mat{0x741925,.17f,.48f},[](float u,float v){
        float y = .873f*u;
        return V3{-2.416f,y,lightArc(y)+(.5f-v)*.044f};
    });
    loft(g,side,40,3,lit(0xff2634,3),[](float u,float v){
        float y = .865f*u;
        return V3{-2.420f-.002f*std::sin(Pi*v),y,lightArc(y)+(.5f-v)*.024f};
    });
    // Finish the arch with a tapered return around the corner of the lens.
    // The red finisher follows the side of the car, clear of the stop face.
    auto turn = [&](float a,float b,float from,float to,Mat m) {
        loft(g,side,16,2,m,[&](float u,float v) {
            float h = .18f+.30f*u*u+(.18f-.105f*u)*lerp(a,b,v);
            V3 p = wrap(1,h,u*.86f);
            return p+V3{-.004f,.002f+.003f*u,0}*lerp(from,to,v);
        });
    };
    constexpr Mat garnet{0x771124,.18f,.4f,.35f};
    turn(-1,-.56f,-.12f,1,garnet);
    turn(-.56f,.56f,1,1,lit(0xff2634,3));
    turn(.56f,1,1,-.12f,garnet);

    // Cut facets below the ribbon. The inner pair leave the center stop
    // lamp clear and the outer prisms get shorter above the brake lenses.
    for (int i=0;i<17;++i) {
        auto prism = [&](float u,float v) {
            float y = .256f+.034f*i+.026f*u+.015f*v;
            float z = lerp(lightArc(y)-.018f,.747f+.041f*smooth(.51f,.26f,y),v);
            return V3{-2.414f-.005f*std::sin(Pi*u),y,z};
        };
        loft(g,side,1,1,garnet,[&](float u,float v){return prism(.5f*u,v);});
        loft(g,side,1,1,Mat{0xff3541,.16f,.39f,.82f},[&](float u,float v){
            return prism(.5f+.5f*u,v);
        });
    }
    for (bool stop : {true,false}) {
        float a = stop ? .525f : .365f, b = stop ? .843f : .472f;
        float height = stop ? .033f : .025f;
        auto optic = [&](float u,float v,float margin,float depth) {
            return V3{depth,lerp(a-margin,b+margin,u),.719f+(.5f-v)*(height+2*margin)};
        };
        for (float edge : {0.f,1.f}) {
            loft(g,side,1,1,edge==0 ? bright : trim,[&](float u,float v) {
                return optic(u,edge,.006f*(1-v),-.004f*v-2.413f);
            },edge==1);
            loft(g,side,1,1,trim,[&](float u,float v) {
                return optic(edge,v,.006f*(1-u),-.004f*u-2.413f);
            },edge==1);
        }
        int cells = stop ? 16 : 6;
        Mat smoked = stop ? Mat{0x54212a,.16f,.37f} : steel(0x93a2ab,.19f);
        for (int i=0;i<cells;++i) {
            loft(g,side,2,2,smoked,[&](float u,float v) {
                float flute = std::sin(Pi*u)*std::sin(Pi*v);
                return optic((i+u)/cells,v,0,-2.417f-.0008f*flute);
            });
        }
    }
}

// A folded sunrise in champagne metal on a graphite enamel ground.
void noseBadge(Geo g,float side) {
    auto point = [](float y,float z,float depth) {
        return endPanel(true,y,.256f-z)+V3{depth,0,0};
    };
    loft(g,side,16,4,graphite,[&](float u,float v) {
        float h = .048f-.043f*u*u;
        return point(.123f*u,(1-2*v)*h,.005f*std::sin(Pi*v)*smooth(1,.91f,u)-.001f);
    },true);
    loft(g,side,16,2,champagne,[&](float u,float v) {
        float arch = .034f*(1-u*u);
        return point(.109f*u,arch-.008f*v,.005f+.002f*std::sin(Pi*v));
    },true);
    loft(g,side,12,2,bright,[&](float u,float v) {
        return point(.086f*u,-.012f-(.013f-.01f*u)*v,.005f+.002f*std::sin(Pi*v));
    },true);
}

// The original fleet plate shares its stamped face with the lamp housings
// and bolt heads in the moving mesh. The carrier seats deep in the recess.
void fleetPlate(Geo g,std::string_view code) {
    // Curve the surround out from the stamping and over the enamel edge.
    auto panel = [](float u,float v,float depth,float inset) {
        float chamfer = .012f*smooth(.37f,.50f,std::abs(v-.5f));
        return V3{depth,u*(.196f-inset-chamfer),(1-2*v)*(.081f-inset)};
    };
    for (float side : {-1.f,1.f}) {
        auto fold = [&](V2 from,V2 to,Mat m) {
            for (float edge : {0.f,1.f}) {
                loft(g,side,1,1,m,[&](float u,float v) {
                    V2 p=lerp(from,to,v);
                    return panel(u,edge,p.x,p.y);
                },edge==1);
            }
            loft(g,side,1,12,m,[&](float u,float v) {
                V2 p=lerp(from,to,u);
                return panel(1,v,p.x,p.y);
            },true);
        };
        fold({.065f,.004f},{.004f,0},trim);
        fold({.004f,0},{-.002f,.005f},champagne);
        fold({-.002f,.005f},{0,.010f},shadow);
        loft(g,side,1,12,Mat{0x1b3242,.34f,.18f,.62f},[&](float u,float v) {
            return panel(u,v,0,.010f);
        });
    }
    g.text({-.002f,0,.041f},{0,1,0},Up,"PORT SABLE",.029f,lit(0x9ad8e3,1.1f));
    g.text({-.002f,0,-.018f},{0,1,0},Up,code,.086f,lit(0xffefd4,1.55f),.66f);
}

void batteryGuard(Geo g,float side) {
    // Tie the lower ends of the ribs into a shallow, turned-up crossmember.
    // Its outer end disappears into the wider shoe below each quarter.
    auto crossmember = [&](float a,float b,float from,float to,Mat m) {
        loft(g,side,16,1,m,[&](float u,float v) {
            float row = .911f-.036f*u*u+lerp(a,b,v);
            V3 p = endPanel(false,.814f*u,row);
            p.x -= lerp(from,to,v);
            return p;
        });
    };
    crossmember(-.014f,0,-.005f,.024f,graphite);
    crossmember(0,.009f,.024f,.026f,titanium);
    crossmember(.009f,.026f,.026f,-.005f,satin);

    // Swept ribs stiffen the guard. Broader outer shoes turn into the two
    // pockets below the quarters, leaving the central channels in shadow.
    for (int i = 0; i < 5; ++i) {
        float center = .093f+i*.182f;
        float width = i == 4 ? .047f : .027f;
        auto rib = [&](float u,float v,float depth) {
            float row = lerp(.76f,.995f,v);
            float y = center*(1+.069f*v)+width*u*(.55f+.45f*v);
            V3 p = endPanel(false,y,row);
            float lift = smooth(0,.31f,v)*smooth(1,.69f,v);
            p.x -= depth*(.012f+.044f*lift)-.007f;
            p.z -= depth*.012f*lift;
            return p;
        };
        for (float edge : {-1.f,1.f}) {
            loft(g,side,1,8,graphite,[&](float u,float v) {
                return rib(edge*lerp(1.f,.38f,u),v,u);
            },edge>0);
        }
        loft(g,side,1,8,steel(0x70787c,.27f),[&](float u,float v) {
            return rib(.38f*(2*u-1),v,1);
        });
        for (float end : {0.f,1.f}) {
            loft(g,side,1,1,trim,[&](float u,float v) {
                return rib((2*u-1)*lerp(1.f,.38f,v),end,v);
            },end==1);
        }
    }
    // Recess the red prism between two folded vanes, clear of the stop lamps.
    auto vane = [](float u,float row,float depth) {
        float angle = smooth(0,.18f,u)*smooth(1,.82f,u);
        V3 p = endPanel(false,1.035f+1.29f*u,row);
        p.x -= depth*angle-.004f;
        return p;
    };
    for (float row : {.776f,.831f}) {
        loft(g,side,14,1,trim,[&](float u,float v) {
            return vane(u,row+.008f*v,.036f*v);
        });
        loft(g,side,14,1,bright,[&](float u,float v) {
            return vane(u,row+.008f+.004f*v,.036f-.004f*v);
        });
        loft(g,side,14,1,graphite,[&](float u,float v) {
            return vane(u,row+.012f+.002f*v,.032f*(1-v));
        });
    }
    auto prism = [&](float u,float v,float depth) {
        return vane(.18f+.64f*u,.796f+.024f*v,depth);
    };
    for (float edge : {0.f,1.f}) {
        loft(g,side,12,1,trim,[&](float u,float v) {
            return prism(u,edge,.014f*v);
        },edge==1);
        loft(g,side,1,3,trim,[&](float u,float v) {
            return prism(edge,v,(.014f+.004f*std::sin(Pi*v))*u);
        },edge==1);
    }
    loft(g,side,12,3,Mat{0xaa2429,.18f,.47f,.12f},[&](float u,float v){
        return prism(u,v,.014f+.004f*std::sin(Pi*v));
    });
}

void mirror(Geo g,float side,Mat paint) {
    auto support = [](float u,float v) {
        V3 axis = lerp(V3{.795f,.804f,.914f},V3{.748f,.967f,.977f},v);
        float taper = 1+.88f*smooth(.46f,.16f,v)+.32f*smooth(.62f,1,v);
        return axis+V3{.026f*std::cos(Tau*u),0,.014f*std::sin(Tau*u)}*taper;
    };
    loft(g,side,12,7,graphite,support,true);
    auto shell = [](float u,float v) {
        float a = Tau*u, b = lerp(-.37f,1.517f,v);
        float w = std::cos(a)*std::cos(b);
        return V3{.739f+.084f*std::sin(b)-.038f*w,
                  .994f+.119f*w,.991f+.052f*std::sin(a)*std::cos(b)+.012f*w};
    };
    loft(g,side,24,2,seal,[&](float u,float v){return shell(u,v*.15f);});
    loft(g,side,24,1,bright,[&](float u,float v){return shell(u,.15f+v*.032f);});
    loft(g,side,24,7,paint,[&](float u,float v){return shell(u,.182f+v*.818f);});
    V3 hub = (shell(0,0)+shell(.5f,0))*.5f;
    auto rim = [&](float u,float v) {
        return lerp(shell(u,0),hub,.115f*v)+V3{.004f*v-.003f*std::sin(Pi*v),0,0};
    };
    loft(g,side,24,3,trim,rim,true);
    for (float end : {0.f,1.f}) {
        auto edge = [&](float u){return end ? shell(u,1) : rim(u,1);};
        V3 center = (edge(0)+edge(.5f))*.5f;
        for (int i=0; i<24; ++i) {
            V3 a = edge(i/24.f), b = edge((i+1)/24.f);
            a.y *= side;
            b.y *= side;
            if ((end == 0) != (side < 0)) std::swap(a,b);
            g.tri({center.x,center.y*side,center.z},a,b,end ? paint : steel(0x9cacb1,.12f));
        }
    }
}

} // namespace

void alba(Geo g,const Spec& s,Mesh* hood) {
    const Mat paint = lacquer(s.color);
    for (float side : {-1.f,1.f}) {
        greenhouse(g,side,paint,hood);
        lowerBody(g,side,paint,s);
        bumper(g,side,true,paint);
        bumper(g,side,false,paint);
        intake(g,side,false);
        intake(g,side,true);
        headlamps(g,side);
        noseBadge(g,side);
        tailLights(g,side);
        batteryGuard(g,side);
        mirror(g,side,paint);
    }
    fleetPlate(g.local({-2.406f,0,.531f}),s.registration);
    g.text({-2.416f,0,.742f},{0,1,0},Up,"A L B A",.062f,Mat{0xeee1c5,.26f,.64f,.34f},.88f);
}

} // namespace night
