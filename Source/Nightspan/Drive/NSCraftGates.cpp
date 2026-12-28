#include "NSGame.h"

namespace night {
namespace {

constexpr Mat gateShell{0x101925,.43f,.44f},gateBevel{0x465669,.32f,.68f};

// The same armoured clasp on the four quadrants of a hoop and on each buoy.
// Y points out of the opening. Both faces read inwards, even looking back.
void clasp(Geo g,Mat lamp,Mat white,bool finish) {
    constexpr std::array<V2,6> rim{{{.5f,-2.4f},{1.4f,-2.4f},{2.3f,-1.8f},
                                     {2.3f,1.8f},{1.4f,2.4f},{.5f,2.4f}}};
    const auto at=[](float x,V2 p){return V3{x,p.x,p.y};};
    for (int i=0;i<6;++i) {
        const V2 a=rim[i],b=rim[(i+1)%6];
        g.quad(at(-.65f,a),at(-.65f,b),at(.65f,b),at(.65f,a),i==2 ? lamp : gateBevel);
    }
    for (float side:{-1.f,1.f}) {
        const auto p=[&](float y,float z,float lift=0.f){return V3{side*(.65f+lift),y,side*z};};
        for (float end:{-1.f,1.f}) {
            const V3 a=p(.5f,end*1.8f),b=p(2.3f,end*1.8f),c=p(1.4f,end*2.4f),d=p(.5f,end*2.4f);
            if (end>0) g.quad(a,b,c,d,gateBevel);
            else g.quad(d,c,b,a,gateBevel);
        }
        if (finish) {
            for (int i=0;i<2;++i) for (int j=0;j<4;++j) {
                const float y=.5f+.9f*i,z=-1.8f+.9f*j;
                g.quad(p(y,z),p(y+.9f,z),p(y+.9f,z+.9f),p(y,z+.9f),(i+j)%2 ? white : gateShell);
            }
        } else {
            g.quad(p(.5f,-1.8f),p(2.3f,-1.8f),p(2.3f,1.8f),p(.5f,1.8f),gateShell);
            for (float y:{.61f,1.31f}) {
                const Mat ink=y<1 ? white : lamp;
                for (float end:{-1.f,1.f}) {
                    const V3 a=p(y,0,.035f),b=p(y+.38f,0,.035f);
                    const V3 c=p(y+.89f,end*1.51f,.035f),d=p(y+.51f,end*1.51f,.035f);
                    if (end>0) g.quad(a,b,c,d,ink);
                    else g.quad(d,c,b,a,ink);
                }
            }
        }
    }
}

void hoop(Geo g,V2 half,V3 eye,float width,int steps,bool finish,Mat white,const auto& light) {
    // Tangent chords keep the whole scored ellipse clear, even at low detail.
    // Offset along its normal so the light strip stays equally thick on tall and wide gates.
    const float scale=1/std::cos(Pi/steps);
    const auto edge=[&](int i) {
        const V2 d=dir(Tau*(float(i%steps)-.5f)/steps);
        const V3 p{0,half.x*d.x*scale,half.y*d.y*scale};
        const V3 out=unit(V3{0,half.y*d.x,half.x*d.y})*width;
        return std::pair{p,out};
    };
    const bool close=steps>=48;
    auto edgeB=edge(0);
    for (int i=0;i<steps;++i) {
        const auto [a,na]=std::exchange(edgeB,edge(i+1));
        const auto& [b,nb]=edgeB;
        const V3 mid=(a+b)*.5f;
        // A chase camera can cut through the rim on a near miss.
        if (std::abs(eye.x)<width+.5f && len(eye-mid)<1.3f*width+.45f+.5f*len(a-b)) continue;
        const Mat lamp=light(.5f+.5f*mid.z/half.y);
        const auto strip=[&](float x,float r,float u,float s,Mat m) {
            const V3 from{x*width,0,0},to{u*width,0,0};
            g.quad(a+from+na*r,a+to+na*s,b+to+nb*s,b+from+nb*r,m);
        };
        strip(-.33f,0,.33f,0,lamp);
        strip(.33f,1,-.33f,1,i%4==0 ? gateBevel : gateShell);
        for (float face:{-1.f,1.f}) {
            if (face*eye.x<=.33f*width) continue;
            const auto band=[&](float r,float s,Mat m) {
                strip(face*.33f,face>0 ? r : s,face*.33f,face>0 ? s : r,m);
            };
            if (finish) {
                band(0,.44f,lamp);
                band(.44f,.72f,i%2 ? white : gateShell);
                band(.72f,1,i%2 ? gateShell : white);
            } else if (close) {
                band(0,.54f,lamp);
                band(.54f,.85f,gateShell);
                band(.85f,1,i%4==0 ? white : gateBevel);
            } else if (steps>=40) {
                band(0,.7f,lamp);
                band(.7f,1,gateShell);
            } else band(0,1,lamp);
        }
    }
    if (!close) return;
    for (V3 out:{V3{0,1,0},V3{0,-1,0},Up,-Up}) {
        const V3 front{1,0,0},foot=out*(out.z ? half.y : half.x);
        if (len(eye-foot-out*width)<2.7f*width+.45f) continue;
        clasp(g.local({foot,front*width,out*width,cross(front,out)*width}),light(.5f+.5f*out.z),white,finish);
    }
}

// The drum's inner tangent and the full-height light rail both mark the
// scoring plane's lateral limit. Nothing crosses the channel overhead.
void raceBuoy(Geo g,float range,bool close,bool finish,Mat white,const auto& light) {
    const int sides=close ? 12 : 6;
    const auto deck=[](float z){return V3{0,1.25f,z};};
    g.cone(deck(-.85f),deck(.46f),1.03f,1.25f,rubber(),sides,false);
    g.tube(deck(.46f),deck(.72f),1.25f,light(0),sides,false);
    g.cone(deck(.72f),deck(1),1.25f,.81f,gateBevel,sides);
    g.box({0,1.08f,3.82f},{.87f,1.38f,5.78f},gateShell);
    const int pieces=close ? 6 : 2;
    const float step=5.82f/pieces,rail=lerp(.46f,1.74f,smooth(120,560,range));
    for (int i=0;i<pieces;++i) {
        const float t=(i+.5f)/pieces;
        g.box({0,.5f*rail,.92f+(i+.5f)*step},{1.04f,rail,step},light(t));
    }
    if (close || finish) clasp(g.local({0,0,3.87f}),light(.5f),white,finish);
    g.box({0,.92f,6.95f},{1.08f,1.84f,.46f},light(1));
    if (!close) return;
    g.box({0,.92f,7.26f},{1.13f,1.91f,.16f},gateBevel);
    g.tube(deck(7.34f),deck(7.84f),.31f,white,8);
    g.tube(deck(7.84f),deck(7.95f),.35f,gateShell,8);
    for (float x:{-.47f,.47f}) {
        g.beam({x,2.12f,.86f},{x,1.07f,2.18f},.18f,.2f,gateBevel);
        g.beam({x,1.68f,5.45f},{x,1.68f,6.73f},.16f,.21f,white);
    }
}

} // namespace

void Game::drawCraftGates(Tile& tile,const Frame& eye,int detail,float daylight) const {
    if (!race.active || !race.craft || race.tag()) return;
    const Course& course=*race.craft;
    const int count=int(course.route.line.size())-1,last=count*course.laps,passed=race.player.next;
    if (count<1) return;
    const float age=race.finished() ? race.over : race.elapsed-race.player.passed;
    const float sun=1+2.6f*daylight;
    const bool boats=mode()==Mode::Boat;
    // Briefly keep the gate behind the player for the flash. Never draw a second
    // copy of a physical gate on the next lap, or a gate beyond the finish.
    const int first=passed>0 && age<1.f && (count>1 || passed==last) ? passed : passed+1;
    const int end=race.finished() ? passed : std::min({last,passed+3,first+count-1});
    for (int n=first;n<=end;++n) {
        const int index=(n-1)%count+1;
        const V3 center=course.route.line[index],delta=center-eye.origin;
        V2 half=craftGateSize(index);
        const float span=std::max(half.x,half.y),distance=len(delta);
        const bool done=n==passed,next=n==passed+1,finish=n==last,featured=next || done || finish;
        if (dot(delta,eye.x)<-1.5f*span-12 || distance>std::min(4000.f,(next ? 150.f : 80.f)*span)) continue;
        const V3 axis=craftGateNormal(course,index),side=unit(cross(Up,axis),V3{0,1,0}),up=cross(axis,side);
        // After a pass, open the scored ring around the chase camera. On
        // a dive the lens can still be outside the ellipse when the jet is
        // already through it. Ease out before the rim crosses the sightline.
        const float behind=dot(player.p-eye.origin,axis);
        if (done && !boats && behind>1) {
            const float t=sat(dot(player.p-center,axis)/behind);
            const V2 lens{dot(delta,side)/half.x,dot(delta,up)/half.y};
            half*=1+t*(2-t)*clamp(len(lens)-.7f,.25f,1.5f);
        }
        const RGB color=done ? 0x2fe6bd : next ? 0xffc315 : 0x59cde9;
        const float flash=done ? smooth(.92f,.08f,age) : 0;
        const float power=1.25f+.7f*smooth(10,45,distance/span);
        const Mat white=lit(0xfff9e7,sun*(next || done ? .85f : .22f));
        // A moving highlight climbs the live gate. On a pass the whole rail
        // turns mint and a white crest runs from the waterline to the crown.
        const auto light=[&](float t) {
            if (done) {
                const float wave=smooth(.27f,0,std::abs(age-.38f*t));
                return lit(mixColor(color,0xdbfff6,.7f*wave),sun*(.22f+flash*(2.8f+3*wave)));
            }
            if (!next) return lit(color,.34f*sun);
            const float phase=.72f*race.elapsed-.57f*t;
            const float sweep=smooth(.19f,0,std::abs(phase-std::floor(phase)-.5f));
            return lit(mixColor(color,0xfff4cc,.36f*sweep),sun*(power+sweep));
        };
        const auto spill=[&](V3 point,float size) {
            if ((!next && !done) || daylight>.95f || len2(point-eye.origin)>110*110) return;
            tile.lights.push_back({point,color,8*size,1200*size*size*(1-daylight)*(1+2*flash)});
        };
        if (boats) {
            const float size=std::max(clamp(.068f*half.x,.75f,1.32f),std::min(2.f,.002f*distance));
            const float range=distance/size;
            const bool close=featured && range<(detail ? 145 : 260);
            for (float s:{-1.f,1.f}) {
                V3 foot=center+side*(s*half.x);
                foot.z=sea.at((foot+side*(s*1.25f*size)).xy()).z;
                const V3 lens=eye.origin-foot;
                if (std::abs(dot(lens,axis))<size+.5f && std::abs(s*dot(lens,side)-1.25f*size)<1.25f*size+.5f &&
                    std::abs(lens.z-3.5f*size)<4.5f*size) continue;
                raceBuoy({tile.mesh,{foot,axis*(s*size),side*(s*size),Up*size}},range,close,finish,white,light);
                spill(foot+Up*(1.45f*size),size);
            }
        } else {
            const float small=std::min(half.x,half.y);
            const float rail=clamp(distance*(next ? .0038f : .002f),small*(next || done ? .08f : .055f),.18f*small);
            const float width=finish ? 1.32f*rail : rail;
            const bool close=featured && distance<(detail ? 8 : 14)*span;
            const int steps=close ? (detail ? 48 : 64) : distance<28*span ? 40 : 24;
            hoop({tile.mesh,{center,axis,side,up}},half,{-dot(delta,axis),-dot(delta,side),-dot(delta,up)},width,steps,finish,white,light);
            for (float s:{-1.f,1.f}) spill(center+side*(s*half.x),clamp(width,.35f,2.4f));
        }
    }
}

} // namespace night
