#include "NSAircraft.h"
#include "NSCoachwork.h"
#include <tuple>

namespace night {
namespace {

constexpr Mat joint{0x343c43,.55f,.18f}, recess{0x0e1318,.83f}, graphite=steel(0x414448,.49f);
constexpr float lip=6.70f, stern=-4.32f, point=11.38f;

Mat tone(Mat m,float scale,float roughness=0) {
    m.color=tint(m.color,scale);
    m.rough+=roughness;
    return m;
}

// Both sides of a joint share the same cut at a turn, including the last corner of a hatch.
template<class P>
void trace(Geo g,const P& p,Mat m,float width,int steps,std::initializer_list<V2> path,
           bool reverse=false,float lift=.012f) {
    const auto first=path.begin(),last=path.end()-1;
    const bool closed=len2(*first-*last)==0;
    float distance=0;
    for (auto it=first;it!=last;++it) {
        const V2 run=it[1]-*it;
        const V2 next=it+1!=last ? it[2]-it[1] : closed ? first[1]-*first : run;
        const float length=len(p(it->x,it->y)-p(it[1].x,it[1].y));
        const int count=std::min(steps,std::max(1,int(std::ceil(length/.065f))));
        for (int j=it==first ? 0 : 1;j<=count;++j) {
            const float t=float(j)/count;
            const V2 q=lerp(*it,it[1],t);
            const V3 du=p(q.x+.001f,q.y)-p(q.x-.001f,q.y);
            const V3 dv=p(q.x,q.y+.001f)-p(q.x,q.y-.001f);
            const V3 n=unit(cross(unit(du),unit(dv)))*(reverse ? -1.f : 1.f);
            const auto across=[&](V2 d){return unit(cross(n,du*d.x+dv*d.y));};
            const V3 a=across(!j && closed ? *last-last[-1] : run);
            const V3 b=across(j==count ? next : run);
            const V3 half=(a+b)*(.5f*width/std::max(.65f,1+dot(a,b)));
            const V3 center=p(q.x,q.y)+n*lift;
            const auto k=g.vertex(center-half,n,{distance+t*length,0},m);
            g.vertex(center+half,n,{distance+t*length,1},m);
            if (j) {
                g.face(k-2,k,k-1);
                g.face(k-1,k,k+1);
            }
        }
        distance+=length;
    }
}

// Paint between two contours. P takes the longitudinal and transverse coordinates.
template<class P>
void inlay(Geo g,const P& p,Mat m,V3 offset,V2 a,V2 b,V2 c,V2 d,int nu,int nv,bool flip=false) {
    skin(g,m,nu,nv,[&](float u,float v) {
        const V2 q=lerp(lerp(a,b,u),lerp(d,c,u),v);
        return p(q.x,q.y)+offset;
    },flip);
}

// The chine becomes the inner top corner of the intake. The lower corner trails it,
// so the belly stations sweep back through the shoulder of the duct.
V3 chine(float x) {
    const float y=section(x,{{stern,1.46f},{-2,1.55f},{.6f,1.40f},{3,1.12f},{lip,.91f},
        {8.55f,.8f},{9.9f,.59f},{10.9f,.27f},{point,.014f}});
    const float z=section(x,{{stern,2.48f},{-2,2.56f},{.6f,2.49f},{3,2.36f},{lip,2.04f},
        {8.9f,1.89f},{10.6f,1.79f},{point,1.68f}});
    return {x,y,z};
}

V3 crown(float x,float v) {
    const V3 edge=chine(x);
    const float ridge=section(x,{{stern,2.47f},{-3,2.51f},{-.8f,2.62f},{2.5f,2.67f},{4.55f,2.82f},
        {5.6f,2.77f},{7.1f,2.45f},{8.6f,2.36f},{9.2f,2.19f},{10.65f,1.91f},{point,1.688f}});
    const float swell=section(x,{{stern,.205f},{-2,.31f},{-.3f,.19f},{1.6f,.033f},{3,0}});
    // The common spine divides over the two engine cases.
    const float arch=v*v*(1.33f-.33f*v);
    const float hump=std::sin(Pi*v);
    return {x,edge.y*v,lerp(ridge,edge.z,arch)+swell*hump*hump};
}

V3 keel(float x,float v) {
    const float sweep=.84f*sat((x-3)/3.7f)*sat((8.9f-x)/2.2f);
    const float y=section(x,{{stern,.84f},{-2,.92f},{1,.89f},{4,.68f},{lip,.37f},
        {8.75f,.275f},{10.5f,.125f},{point,.005f}});
    const float z=section(x,{{stern,1.50f},{-3,1.24f},{-1.7f,1.025f},{2,.97f},{lip,1.07f},
        {8.75f,1.18f},{10.45f,1.37f},{point,1.672f}});
    return {x-sweep,y*v,z+v*v*section(x,{{stern,-.105f},{-2,.018f},{lip,.05f},{9,.037f},{point,.001f}})};
}

V3 ductCorner(float x) {
    const float y=section(x,{{stern,1.925f},{-2,2.08f},{.45f,2.19f},{3,2.215f},{lip,1.92f}});
    const float z=section(x,{{stern,2.06f},{-2,2.12f},{1,2.14f},{3,2.13f},{lip,2.f}});
    return {x-.92f*sat((x-3)/3.7f),y,z};
}

V3 shoulder(float x,float v) {
    v*=.937f;
    V3 q=lerp(chine(x),ductCorner(x),v);
    q.z+=v*(1-v)*section(x,{{stern,-.34f},{-.8f,-.20f},{3,-.04f},{lip,0}});
    return q;
}

V3 lowerEdge(float x) {
    return {x-1.57f*sat((x-3)/3.7f),
        section(x,{{stern,1.46f},{-2,1.66f},{.8f,1.68f},{3,1.57f},{lip,1.26f}}),
        section(x,{{stern,1.53f},{-2,1.14f},{0,1.04f},{3,1.02f},{lip,1.045f}})};
}

V3 flank(float x,float v) {
    return lerp(ductCorner(x),lowerEdge(x),lerp(.061f,1.f,v));
}

V3 bevel(float x,float v) {
    return lerp(shoulder(x,1),flank(x,0),v);
}

V3 belly(float x,float v) {
    return lerp(lowerEdge(x),keel(x,1),v);
}

V3 jaw(float x,float v) {
    const V3 a=chine(x),b=keel(x,1);
    V3 p=lerp(a,b,v);
    p.y+=(a.y-b.y)*v*(1-v)*smooth(lip,9.2f,x)*.84f;
    return p;
}

void fuselage(Geo g,Mat paint,int detail) {
    const int across=detail==0 ? 16 : detail==1 ? 9 : 5;
    const Mat bottom=tone(paint,1.095f,.045f),edge=tone(paint,1.15f,.065f);
    const Mat rail=tone(paint,1.17f,-.075f),side=tone(paint,.94f,.025f);
    // Matching longitudinal cuts on all facets keep the return at the intake continuous.
    const auto band=[&](float a,float b,int n,Mat upper,Mat lower) {
        const auto part=[&](auto p,int count,Mat m,bool flip=false) {
            skin(g,m,n,count,[&](float u,float v){return p(lerp(a,b,u),v);},flip);
        };
        part(crown,across,upper);
        part(keel,across/2,lower,true);
        if (b<=lip) {
            part(shoulder,across/2,upper);
            part(bevel,1,rail);
            part(flank,2,side);
            part(belly,2,lower);
        } else {
            part(jaw,across/2,lower);
        }
    };
    band(stern,3,detail==0 ? 36 : detail==1 ? 18 : 8,paint,bottom);
    band(3,lip,detail==0 ? 24 : detail==1 ? 12 : 6,paint,bottom);
    band(lip,8.9f,detail==0 ? 20 : detail==1 ? 10 : 5,paint,bottom);
    band(8.9f,point,detail==0 ? 24 : detail==1 ? 12 : 6,edge,edge);

    // Caps follow the same samples as the loft. The aft one is deep in the exhaust.
    const auto cap=[&](auto p,float x,int n,bool back) {
        const V3 center=back ? V3{stern,0,2.02f} : V3{11.4f,0,1.68f};
        for (int i=0;i<n;++i) {
            const V3 a=p(x,float(i)/n),b=p(x,float(i+1)/n);
            if (back) g.tri(center,a,b,recess);
            else g.tri(center,b,a,edge);
        }
    };
    cap(crown,stern,across,true);
    cap(shoulder,stern,across/2,true);
    cap(bevel,stern,1,true);
    cap(flank,stern,2,true);
    cap(belly,stern,2,true);
    cap(crown,point,across,false);
    cap(jaw,point,across/2,false);
    const auto returnSkin=[](float x,float v){return keel(x,1-v);};
    cap(returnSkin,stern,across/2,true);
    cap(returnSkin,point,across/2,false);
}

// Roll the intake lip all the way round the clipped upper corner.
void intake(Geo g,Mat paint,int detail) {
    using Ring=std::array<V3,5>;
    const Ring rim{chine(lip),shoulder(lip,1),flank(lip,0),lowerEdge(lip),keel(lip,1)};
    const Ring throat{V3{4.18f,.96f,1.97f},{4.1f,1.78f,1.90f},{4.08f,1.82f,1.85f},
                      {3.8f,1.33f,1.20f},{3.8f,.64f,1.23f}};
    const V3 center=(rim[0]+ductCorner(lip)+rim[3]+rim[4])*.25f;
    Ring edge{},seal{},inside{};
    for (std::size_t i=0;i<rim.size();++i) {
        edge[i]=lerp(rim[i],center,.073f)-V3{.024f,0,0};
        seal[i]=lerp(rim[i],center,.111f)-V3{.087f,0,0};
        inside[i]=lerp(seal[i],throat[i],.23f);
    }
    for (std::size_t i=0;i<rim.size();++i) {
        const auto j=(i+1)%rim.size();
        g.quad(rim[j],rim[i],edge[i],edge[j],tone(paint,1.21f,-.085f));
        g.quad(edge[j],edge[i],seal[i],seal[j],steel(0x69717a,.43f));
        g.quad(seal[j],seal[i],inside[i],inside[j],tone(paint,.45f,.15f));
        const auto duct=[&](float a,float b,Mat m) {
            g.quad(lerp(inside[j],throat[j],a),lerp(inside[i],throat[i],a),
                   lerp(inside[i],throat[i],b),lerp(inside[j],throat[j],b),m);
        };
        if (!detail) {
            duct(0,.055f,graphite);
            duct(.055f,.34f,Mat{0x1c252d,.71f});
            duct(.34f,1,recess);
        } else duct(0,1,recess);
        g.tri({4.f,1.17f,1.57f},throat[j],throat[i],Mat{0x05080b,.95f});
    }
}

void canopy(Geo g,Mat paint,int detail) {
    // Single gold-coated bubble. The sill flares towards the fuselage while the
    // perimeter frame comes to a shallow V at either end of the glass.
    const auto dome=[](float u,float v) {
        const float x=lerp(5.48f,8.94f,u);
        const float width=section(x,{{5.48f,.035f},{5.94f,.44f},{6.57f,.503f},{7.2f,.498f},
            {8.02f,.405f},{8.54f,.292f},{8.94f,.024f}});
        const float height=section(x,{{5.48f,2.795f},{5.95f,2.99f},{6.53f,3.161f},{7.05f,3.23f},
            {7.39f,3.204f},{8.12f,2.91f},{8.64f,2.54f},{8.94f,2.282f}});
        const float foot=crown(x,width/chine(x).y).z-.023f;
        const float theta=v*1.39f;
        const float y=width*std::sin(theta);
        const float z=lerp(foot,height,(std::cos(theta)-.17981f)/.82019f);
        return V3{x,y,z};
    };
    const int panes=detail==0 ? 32 : detail==1 ? 16 : 9;
    const int ribs=detail==0 ? 14 : detail==1 ? 8 : 5;
    const auto bubble=[&](float u,float t) {
        return dome(lerp(.091f+.106f*t*t,.936f-.101f*t*t,u),t);
    };
    Mat glazing=glass(0x98703b,.76f);
    if (!detail) {
        glazing=clear(92);
        glazing.color=0x422b13;
        // Project the opening down onto the curved deck, just under the opaque sill.
        skin(g,recess,panes,8,[&](float u,float v) {
            const V3 p=bubble(u,.92f*v);
            return crown(p.x,p.y/chine(p.x).y)+Up*.011f;
        });
    }
    const auto strip=[&](float a,float b,float c,float d,int n,int k,Mat m) {
        skin(g,m,n,k,[&](float u,float v) {
            return bubble(lerp(a,b,u),lerp(c,d,v));
        });
    };
    const Mat frame=tone(paint,1.11f),seal{0x232527,.34f,.29f};
    for (const auto& [start,stop,count,m] : {
             std::tuple{0.f,.825f,ribs,glazing},
             std::tuple{.825f,.85f,1,seal},std::tuple{.85f,1.f,3,frame}}) {
        strip(.0f,.012f,start,stop,1,count,seal);
        strip(.012f,.986f,start,stop,panes,count,m);
        strip(.986f,1.f,start,stop,1,count,seal);
        for (int end=0;end<2;++end) {
            skin(g,frame,4,count,[&](float u,float v) {
                const float t=lerp(start,stop,v);
                const float s=end ? lerp(.936f-.101f*t*t,1.f,u) : u*(.091f+.106f*t*t);
                V3 p=dome(s,t);
                p.z-=.067f*(end ? u : 1-u);
                return p;
            });
        }
    }
    if (!detail) {
        trace(g,dome,joint,.026f,28,{{.15f,.965f},{.866f,.965f}},false,.006f);
        for (float u : {.22f,.38f,.69f,.82f})
            trace(g,dome,graphite,.025f,2,{{u,.91f},{u+.032f,.91f}},false,.007f);
    }
}

// One common edged section for the wings, stabilators and fins. Span is in metres
// and chord is a fraction measured aft from the leading edge.
V3 foil(V3 front,float rear,V3 normal,float depth,float chord,float side) {
    const float thick=chord<.025f ? lerp(.10f,.38f,chord/.025f) :
        section(chord,{{.025f,.38f},{.15f,.82f},{.37f,1},{.64f,.82f},{.79f,.56f},{1,.085f}});
    front.x=lerp(front.x,rear,chord);
    return front+normal*(side*(.006f+depth*thick));
}

template<class P>
void plane(Geo g,Mat paint,int detail,const P& p,std::initializer_list<float> spans) {
    const Mat edge=tone(paint,1.225f,-.065f),under=tone(paint,1.075f,.045f);
    const auto tip=[&](float s,float a,float b,int k,bool inner) {
        skin(g,edge,k,1,[&](float u,float v){return p(s,lerp(a,b,u),2*v-1);},inner);
    };
    for (auto it=spans.begin()+1;it!=spans.end();++it) {
        const float start=it[-1],end=*it;
        const int n=std::max(1,int(std::ceil((end-start)*(detail==0 ? 5.f : detail==1 ? 2.f : .8f))));
        const auto band=[&](float a,float b,int count,Mat upper,Mat lower) {
            for (float side : {-1.f,1.f}) {
                skin(g,side>0 ? upper : lower,n,count,[&](float u,float v){
                    return p(lerp(start,end,u),lerp(a,b,v),side);
                },side<0);
            }
            if (it==spans.begin()+1) tip(start,a,b,count,true);
            if (it+1==spans.end()) tip(end,a,b,count,false);
        };
        if (!detail) {
            band(0,.025f,1,tone(paint,1.31f,-.105f),edge);
            band(.025f,.053f,2,edge,edge);
        } else band(0,.053f,1,edge,edge);
        band(.053f,.16f,detail ? 1 : 3,tone(paint,1.055f,-.025f),under);
        band(.16f,.765f,detail==0 ? 10 : detail==1 ? 5 : 2,paint,under);
        const Mat control=tone(paint,.91f,.055f);
        if (!detail) {
            band(.765f,.95f,4,control,under);
            band(.95f,1,1,tone(paint,1.09f,-.035f),edge);
        } else band(.765f,1,2,control,under);
        for (float w : {0.f,1.f})
            skin(g,edge,n,1,[&](float u,float v){return p(lerp(start,end,u),w,2*v-1);},w>0);
    }
}

V3 wing(float s,float w,float side) {
    const float lead=2.91f-.9f*(s-2.2f);
    const float rear=s<3.05f ? -4.045f+.97f*(3.05f-s) : s<6.02f ? -4.045f+.324f*(s-3.05f) : -3.08272f+.96f*(s-6.02f);
    return foil({lead,s,2.07f-.0404f*(s-1.6f)},rear,Up,lerp(.215f,.044f,(s-1.6f)/5.2f),w,side);
}

V3 stabilator(float s,float w,float side) {
    const float lead=s<3.06f ? -4.31f+1.11f*(3.06f-s) : -4.31f-1.015f*(s-3.06f);
    const float rear=s<2.84f ? -7.50f+.958f*(2.84f-s) : -7.50f+.309f*(s-2.84f);
    return foil({lead,s,2.026f-.019f*(s-1.48f)},rear,Up,lerp(.132f,.043f,(s-1.48f)/3.02f),w,side);
}

V3 fin(float z,float w,float side) {
    const float s=(z-2.04f)/3.06f;
    // Measure thickness in a horizontal cut so the tip remains level.
    return foil({lerp(-1.40f,-2.99f,s),lerp(1.455f,2.945f,s),z},lerp(-5.84f,-4.27f,s),
                {0,-1,0},lerp(.139f,.047f,s),w,side);
}

void surfaces(Geo g,Mat paint,int detail) {
    plane(g,paint,detail,wing,{1.6f,3.05f,6.02f,6.8f});
    plane(g,paint,detail,stabilator,{1.48f,2.84f,3.06f,4.50f});
    plane(g,paint,detail,fin,{2.04f,5.10f});
    if (detail>=2) return;
    const Mat dark=tone(paint,.79f,.06f),pale=tone(paint,1.205f,-.055f),line=tone(paint,.64f,.08f);
    const auto top=[](float s,float w){return wing(s,w,1);};
    const auto tail=[](float s,float w){return stabilator(s,w,1);};
    const V3 lift=Up*(detail ? .014f : .006f);
    // Low-contrast fields terminate before the light erosion strips and hinge gaps.
    inlay(g,top,dark,lift,{2.11f,.18f},{3.05f,.19f},{3.05f,.67f},{2.11f,.58f},6,8);
    inlay(g,top,dark,lift,{3.05f,.19f},{4.30f,.23f},{4.38f,.54f},{3.05f,.67f},8,8);
    inlay(g,top,dark,lift,{4.3f,.23f},{4.53f,.31f},{4.71f,.47f},{4.38f,.54f},3,6);
    inlay(g,top,dark,lift,{4.62f,.59f},{5.41f,.33f},{5.92f,.43f},{5.65f,.71f},7,6);
    inlay(g,top,pale,lift,{6.59f,.054f},{6.8f,.054f},{6.8f,.964f},{6.63f,.942f},2,12);
    inlay(g,tail,dark,lift,{1.61f,.18f},{2.84f,.173f},{2.84f,.84f},{1.61f,.65f},6,9);
    inlay(g,tail,dark,lift,{2.84f,.173f},{3.49f,.33f},{3.75f,.65f},{2.84f,.84f},6,9);
    inlay(g,tail,pale,lift,{4.29f,.054f},{4.5f,.054f},{4.5f,.97f},{4.29f,.89f},2,11);
    for (float side : {-1.f,1.f}) {
        const auto blade=[&](float z,float w){return fin(z,w,side);};
        const V3 outward{0,-side*(detail ? .013f : .006f),0};
        inlay(g,blade,dark,outward,{2.62f,.19f},{4.48f,.22f},{4.38f,.5f},{2.96f,.59f},11,7,side<0);
        inlay(g,blade,pale,outward,{4.92f,.053f},{5.1f,.053f},{5.1f,.987f},{4.92f,.987f},2,12,side<0);
        const float clearance=detail ? .019f : .012f;
        trace(g,blade,line,.035f,12,{{2.29f,.98f},{2.29f,.705f},{4.39f,.68f},{4.39f,1}},side<0,clearance);
        if (!detail) {
            trace(g,blade,line,.026f,12,{{2.43f,.109f},{4.88f,.124f}},side<0);
            trace(g,blade,joint,.032f,5,{{4.91f,.096f},{4.91f,.96f}},side<0);
            trace(g,blade,pale,.061f,6,{{4.0f,.157f},{4.78f,.186f}},side<0);
            trace(g,blade,line,.024f,7,{{3.22f,.713f},{3.22f,.99f}},side<0);
        }
        const auto panel=[&](float s,float w){return wing(s,w,side);};
        trace(g,panel,joint,.039f,12,{{2.46f,.765f},{3.05f,.765f},{6.02f,.765f}},side<0,clearance);
        trace(g,panel,line,.029f,12,{{2.67f,.16f},{3.05f,.16f},{6.02f,.16f},{6.54f,.16f}},side<0,clearance);
        for (float s : {2.72f,4.58f,6.02f}) trace(g,panel,joint,.034f,5,{{s,.765f},{s,1}},side<0,clearance);
        if (detail) continue;
        trace(g,panel,line,.026f,10,{{2.83f,.16f},{2.83f,.234f},{2.98f,.258f},{2.98f,.729f}},side<0);
        trace(g,panel,line,.027f,6,{{4.54f,.017f},{4.54f,.16f}},side<0);
        trace(g,panel,line,.028f,9,{{6.02f,.765f},{6.63f,.794f},{6.63f,.061f}},side<0);
        trace(g,panel,line,.029f,8,{{3.05f,.95f},{5.97f,.95f}},side<0);
        trace(g,panel,pale,.048f,5,{{5.17f,.853f},{5.76f,.855f}},side<0);
        for (float s : {2.90f,4.34f,4.76f,5.81f}) {
            trace(g,panel,graphite,.051f,2,{{s,.751f},{s,.8f}},side<0,.016f);
            trace(g,panel,pale,.03f,2,{{s+.05f,.755f},{s+.05f,.79f}},side<0,.016f);
        }
    }
    if (detail) return;
    trace(g,tail,line,.03f,8,{{1.67f,.128f},{3.06f,.11f},{4.31f,.119f}});
    trace(g,tail,line,.029f,8,{{1.48f,.885f},{2.84f,.91f},{4.33f,.876f}});
    trace(g,tail,line,.026f,12,{{2.26f,.119f},{2.26f,.896f}});
    // Flush diamond access plates outboard of the flap line.
    inlay(g,top,graphite,lift*1.8f,{6.12f,.458f},{6.24f,.393f},{6.39f,.466f},{6.26f,.527f},3,3);
    inlay(g,top,pale,lift*2.4f,{6.18f,.458f},{6.24f,.431f},{6.32f,.466f},{6.26f,.50f},2,2);
}

// The two movable-looking paddles share a throat, with separate inner ceramic
// panels, lip returns and a staggered heat shield along the hinge.
void nozzle(Geo g,Mat paint,int detail) {
    constexpr Mat hot=steel(0x6f6862,.52f),cool=steel(0x827f79,.4f),ceramic{0x5a5049,.74f,.2f};
    constexpr float inner=.23f,outer=1.45f;
    for (float side : {-1.f,1.f}) {
        const auto blade=[&](float t,float u,float h) {
            const float tooth=std::abs(t-.5f)*2;
            const V3 a{-4.25f,lerp(inner,outer,t),2.02f+side*.63f};
            const V3 b{-4.91f-.21f*tooth,a.y,2.02f+side*.582f};
            const V3 c{-5.62f+.33f*tooth,a.y,2.02f+side*.387f};
            V3 q=u<.5f ? lerp(a,b,u*2) : lerp(b,c,u*2-1);
            q.z-=side*h*lerp(.11f,.047f,u);
            return q;
        };
        const int count=detail==0 ? 12 : detail==1 ? 6 : 2;
        for (int j=0;j<count;++j) {
            const float a=float(j)/count,b=float(j+1)/count;
            const auto sheet=[&](float start,float end,float h,Mat m,float lo=0,float hi=1) {
                skin(g,m,1,1,[&](float u,float v){
                    return blade(lerp(a,b,lerp(lo,hi,u)),lerp(start,end,v),h);
                },(side<0)!=(h>0));
            };
            const float seam=detail ? 0.f : .15f;
            sheet(0,detail ? .5f : .47f,0,j%2 ? graphite : tone(graphite,1.08f));
            sheet(.5f,.953f,0,j%3==1 ? cool : hot,seam);
            sheet(.953f,1,0,cool);
            sheet(0,.5f,1,recess);
            sheet(.5f,1,1,j%3==2 ? ceramic : tone(ceramic,.86f),seam);
            skin(g,graphite,1,1,[&](float u,float v){return blade(lerp(a,b,u),1,v);},side<0);
            if (!detail) {
                sheet(.47f,.5f,0,steel(0x302e30,.57f));
                sheet(.5f,.953f,0,graphite,0,seam);
                sheet(.5f,1,1,joint,0,seam);
                const float k0=j%2 ? .31f : .115f,k1=j%2 ? .115f : .31f;
                const V3 bias=Up*(side*.006f);
                skin(g,tone(paint,.89f),1,1,[&](float u,float v){
                    return blade(lerp(a,b,u),lerp(0.f,lerp(k0,k1,u),v),0)+bias;
                },side<0);
            }
        }
        for (float t : {0.f,1.f}) {
            skin(g,graphite,2,1,[&](float u,float v){return blade(t,u,v);},(t>0)==(side>0));
        }
    }
    // Faceted fairings outside the exhaust and between the engines.
    for (float lateral : {-1.f,1.f}) {
        const float y=lateral<0 ? inner : outer;
        const float end=lateral<0 ? -6.29f : -6.01f;
        const auto fair=[&](float u,float v,float side) {
            const float w=lerp(.575f,.048f,u);
            const float x=lerp(-4.24f,end,u);
            const float span=lateral<0 ? y*(1-v)*(1-.76f*smooth(.56f,1.f,u)) : y+.51f*v*(1-.60f*u);
            return V3{x,span,
                2.02f+side*w*lerp(1.f,lateral<0 ? .89f : .15f,v)};
        };
        for (float side : {-1.f,1.f}) {
            const auto panel=[&](float u,float v){return fair(u,v,side);};
            skin(g,tone(paint,.93f,.04f),5,2,panel,lateral==side);
            if (!detail) {
                trace(g,panel,graphite,.029f,4,{{.48f,.04f},{.62f,.94f}},lateral==side);
                trace(g,panel,graphite,.026f,4,{{.81f,.06f},{.85f,.94f}},lateral==side);
            }
        }
        for (float v : {0.f,1.f}) {
            if (v>0 && lateral<0) continue;
            skin(g,v>0 ? paint : graphite,5,2,[&](float u,float s){return fair(u,v,2*s-1);},(lateral<0)==(v>0));
        }
        skin(g,graphite,1,1,[&](float u,float v){return fair(1,u,2*v-1);},lateral>0);
        // Sloping walls converge behind the exit, leaving a diamond-shaped tip.
        for (float side : {-1.f,1.f}) {
            const auto wall=[&](float u,float v) {
                const V3 edge=lerp(V3{-4.26f,y,2.02f+side*.525f},V3{-5.29f,y,2.02f+side*.34f},u);
                return lerp(fair(.78f*u,0,0),edge,v)+V3{0,-lateral*.008f,0};
            };
            skin(g,ceramic,3,1,wall,side==lateral);
            if (!detail) {
                for (float u : {.18f,.35f,.52f,.69f,.86f})
                    trace(g,wall,graphite,.018f,2,{{u,.02f},{u,.98f}},side==lateral,.004f);
            }
        }
    }
}

void panels(Geo g,Mat paint,int detail) {
    if (detail>=2) return;
    const Mat edge=tone(paint,1.19f,-.055f),dark=tone(paint,.81f,.07f),line=tone(paint,.64f,.09f);
    const V3 lift=Up*(detail ? .017f : .007f);
    // Contours running aft from the intakes and over the engine cases.
    inlay(g,shoulder,edge,lift,{6.31f,0},{lip,0},{lip,1},{6.31f,1},3,5);
    inlay(g,flank,edge,V3{0,.008f,0},{6.39f,0},{lip,0},{lip,1},{6.39f,1},2,3);
    inlay(g,crown,dark,lift,{-3.56f,.48f},{-2.62f,.315f},{-2.22f,.96f},{-3.17f,.95f},8,10);
    inlay(g,crown,dark,lift,{-2.62f,.315f},{-.65f,.28f},{-.45f,.88f},{-2.22f,.96f},12,10);
    inlay(g,crown,dark,lift,{-.65f,.28f},{.68f,.52f},{.31f,.81f},{-.45f,.88f},8,9);
    inlay(g,shoulder,dark,lift,{1.46f,.12f},{4.86f,.09f},{5.36f,.32f},{2.55f,.66f},16,4);
    inlay(g,crown,graphite,lift,{4.02f,.24f},{4.59f,.24f},{4.48f,.69f},{3.91f,.69f},4,6);
    trace(g,crown,line,.033f,6,{{8.9f,0},{8.9f,.36f},{8.81f,.5f},{8.98f,.73f},{8.9f,1}});
    trace(g,jaw,line,.033f,5,{{8.9f,0},{8.81f,.28f},{8.98f,.57f},{8.87f,.76f},{8.9f,1}});
    const float clearance=detail ? .025f : .014f;
    trace(g,crown,line,.031f,12,{{-4.26f,.215f},{-2.1f,.19f},{.4f,.15f}},false,clearance);
    trace(g,crown,line,.031f,12,{{-4.26f,.915f},{-1.74f,.89f},{.58f,.87f}},false,clearance);
    if (detail) return;
    // Sawtooth boundaries at the exhaust shrouds and the small panels on the spine.
    const std::initializer_list<V2> shroud{{-4.02f,0},{-3.72f,.125f},{-4.02f,.25f},{-3.72f,.375f},
        {-4.02f,.5f},{-3.72f,.625f},{-4.02f,.75f},{-3.72f,.875f},{-4.02f,1}};
    for (auto p=shroud.begin()+1;p!=shroud.end();++p) {
        inlay(g,crown,edge,lift,{stern,p[-1].y},p[-1],*p,{stern,p->y},3,3);
    }
    trace(g,crown,graphite,.028f,4,shroud,false,.016f);
    // A pair of stepped access covers follows the bulge of each engine case.
    const Mat cover=tone(paint,.9f,.025f);
    inlay(g,crown,cover,lift,{-3.38f,0},{-.25f,0},{.04f,.116f},{-3.09f,.15f},18,4);
    trace(g,crown,line,.026f,9,{{-2.76f,.2f},{-2.52f,.34f},{-2.7f,.47f},{-2.34f,.73f},{-2.54f,.895f}},false,.017f);
    trace(g,crown,line,.026f,9,{{-.83f,.17f},{-.63f,.31f},{-.83f,.47f},{-.47f,.73f},{-.65f,.88f}},false,.017f);
    trace(g,crown,line,.029f,7,{{.49f,0},{.49f,.16f},{.64f,.234f},{1.59f,.223f},{1.72f,.11f},{1.72f,0}});
    inlay(g,crown,tone(paint,1.1f,-.04f),lift,{.65f,0},{1.61f,0},{1.5f,.19f},{.74f,.19f},5,4);
    for (float x : {.74f,.953f,1.16f,1.37f})
        trace(g,crown,line,.027f,2,{{x,0},{x+.066f,.08f},{x,.167f}},false,.015f);
    trace(g,crown,line,.03f,9,{{1.98f,0},{1.98f,.32f},{2.28f,.55f},{3.65f,.66f},{4.1f,.86f}});
    trace(g,crown,line,.03f,11,{{5.21f,0},{5.21f,.37f},{5.51f,.63f},{6.6f,.78f},{8.16f,.69f}});
    trace(g,crown,line,.024f,5,{{6.61f,.84f},{6.44f,.84f},{6.3f,.68f},{5.89f,.68f},{5.75f,.84f},{5.48f,.84f}});
    trace(g,shoulder,line,.03f,11,{{2.82f,.97f},{2.97f,.82f},{3.33f,.82f},{3.45f,.69f},{5.94f,.68f},{6.25f,.42f}});
    for (int i=0;i<7;++i) {
        const float x=4.f+i*.079f;
        trace(g,crown,steel(0x727b82,.48f),.039f,5,{{x+.062f,.278f},{x-.025f,.645f}},false,.016f);
    }
    inlay(g,shoulder,graphite,lift*2,{4.75f,.39f},{4.91f,.39f},{5.55f,.74f},{5.39f,.74f},4,3);
    inlay(g,shoulder,edge,lift*2,{4.65f,.39f},{4.73f,.39f},{5.37f,.74f},{5.29f,.74f},4,3);
    inlay(g,crown,dark,lift,{5.14f,.805f},{5.62f,.805f},{5.78f,.965f},{5.33f,.965f},4,3);
    inlay(g,flank,cover,{0,.008f,0},{1.25f,.22f},{4.79f,.22f},{4.56f,.44f},{1.58f,.44f},18,2);
    inlay(g,flank,dark,{0,.008f,0},{4.99f,.17f},{6.12f,.17f},{5.91f,.63f},{5.18f,.45f},7,3);
    trace(g,flank,line,.03f,12,{{-2.f,.59f},{-1.7f,.81f},{1.35f,.81f},{1.57f,.64f},{4.73f,.64f},{5.f,.42f}});
    trace(g,flank,line,.027f,6,{{-1.09f,.22f},{-.88f,.4f},{-.97f,.5f},{-.42f,.94f},{.52f,.94f},{.6f,.74f},{.41f,.62f},{.55f,.45f},{.38f,.22f}});
    trace(g,flank,line,.029f,16,{{1.25f,.22f},{1.58f,.44f},{4.56f,.44f},{4.79f,.22f},{1.25f,.22f}},false,.016f);
    trace(g,jaw,line,.026f,7,{{6.89f,.18f},{7.03f,.34f},{7.43f,.34f},{7.56f,.18f},{6.89f,.18f}});
    trace(g,jaw,edge,.05f,6,{{7.85f,.24f},{8.34f,.24f}});
    // Closed door outlines follow the underside at the nose and main struts.
    trace(g,keel,line,.03f,7,{{5.89f,0},{6.08f,.78f},{6.69f,.78f},{7.68f,.78f},{7.76f,0}},true);
    trace(g,belly,line,.031f,7,{{-.76f,.01f},{-.76f,.88f},{-.48f,.68f},{.63f,.68f},{.46f,.44f},{.61f,.19f},{.54f,.01f}});
    trace(g,keel,line,.028f,11,{{-1.04f,.13f},{1.93f,.13f},{2.3f,.67f},{4.21f,.67f}},true);
}

} // namespace

void f22(Geo g,Mat paint,int detail) {
    Mesh half;
    Geo starboard{half};
    fuselage(starboard,paint,detail);
    intake(starboard,paint,detail);
    canopy(starboard,paint,detail);
    surfaces(starboard,paint,detail);
    nozzle(starboard,paint,detail);
    panels(starboard,paint,detail);
    mirrorBody(g,half);
    for (float side : {-1.f,1.f}) {
        const V3 p{-1.39f,side*6.78f,1.86f};
        g.ellipsoid(p,{.139f,.02f,.058f},glass(side>0 ? 0x148367 : 0xb32c26,.36f),detail ? 8 : 16,detail ? 4 : 8);
    }
}

} // namespace night
