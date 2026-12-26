#include "NSMesh.h"

namespace night {

void parkLoopGeometry(Geo g,const StuntPark& park,RGB color,int detail) {
    constexpr float edge=StuntPark::LoopHalfWidth;
    const bool marine=zoneAt(park.center)==Zone::Breakwater;
    const int bays=park.loopRadius()<27 ? 32 : 40;
    const int steps=detail==0 ? 8 : detail==1 ? 4 : 2;
    const int count=bays*steps;
    std::vector<Frame> sections(count+1);
    std::vector<float> distance(count+1);
    for (int i=0;i<=count;++i) {
        Frame& f=sections[i];
        f=park.loop(Tau*(float(i)/count));
        if (i) distance[i]=distance[i-1]+len(f.origin-sections[i-1].origin);
    }

    // Sweep the cross section in perimeter order. The two ends meet separate
    // lanes of the yard, just proud of its finish where the curve runs flat.
    const float lift=detail==0 ? .014f : detail==1 ? .021f : .032f;
    auto strip=[&](V2 a,V2 b,Mat finish,int first,int last) {
        const V3 normal{0,a.y-b.y,b.x-a.x};
        for (int i=first;i<=last;++i) {
            const Frame& f=sections[i];
            const float s=distance[i];
            const V3 n=f.vector(normal);
            auto put=[&](V2 p,float across) {
                Mat mat=finish;
                V2 uv{p.x/4,s/4};
                if (mat.surface==Surface::Asphalt) {
                    // Speedway paving coordinates follow the climb, including
                    // where a projection onto the ground would stand still.
                    mat.glow=14+p.x*.25f;
                    mat.metal=s/128;
                } else if (mat.surface==Surface::Marking) {
                    uv={.336f+.402f*across,s/3.2f};
                } else if (mat.surface==Surface::Wall) {
                    uv=V2{p.x,s}/sheetSize(mat);
                }
                return g.vertex(f.point({0,p.x,p.y}),n,uv,mat);
            };
            const auto j=put(a,0);
            put(b,1);
            if (i==first) continue;
            g.face(j-2,j,j+1);
            g.face(j-2,j+1,j-1);
        }
    };

    // Paint replaces the asphalt between the same stations. Even at the
    // crown there is no second layer to flicker or cut through the road.
    constexpr Mat asphalt{0xa5aab0,.46f,0,0,Surface::Asphalt};
    constexpr Mat white{0xece9da,.46f,0,.21f,Surface::Marking};
    const Mat guide{color,.42f,0,.58f,Surface::Marking};
    const Mat concrete=faced(Cover::Cast,marine ? 0xa3b5b5 : 0xbcb2a0,.68f);
    const Mat fascia{marine ? 0x156576u : 0x9c4123u,.43f,.42f};
    const Mat chord{marine ? 0x356372u : 0x764332u,.39f,.56f};
    const Mat enamel=lit(color,.82f);
    constexpr Mat steelwork=steel(0x858f94,.48f);
    constexpr Mat brace=steel(0xb1b8b8,.4f);
    constexpr float center=.12f,soffit=-.44f;
    const float depth=marine ? 2.14f : 2.55f;
    strip({edge,soffit},{-edge,soffit},concrete,0,count);
    for (int i=0;i<=count;i+=steps) {
        const bool dash=(i/steps)%2==0;
        strip({-center,lift},{center,lift},dash ? white : asphalt,
              std::max(0,i-steps/2),std::min(count,i+steps/2));
    }
    for (int i:{0,count}) {
        Geo joint=g.local(sections[i]);
        const float y=i ? -edge : edge;
        joint.quad({0,-y,soffit},{0,-y,lift},{0,y,lift},{0,y,soffit},steelwork);
    }
    for (float side:{-1.f,1.f}) {
        auto band=[&](V2 a,V2 b,Mat mat) {
            if (side<0) std::swap(a,b);
            strip({a.x*side,a.y},{b.x*side,b.y},mat,0,count);
        };
        band({center,lift},{edge-1.20f,lift},asphalt);
        band({edge-1.20f,lift},{edge-1,lift},white);
        band({edge-1,lift},{edge-.76f,lift},asphalt);
        band({edge-.76f,lift},{edge-.24f,lift},guide);
        band({edge-.24f,lift},{edge,lift},concrete);
        band({edge,lift},{edge,-.13f},enamel);
        band({edge,-.13f},{edge,soffit},fascia);

        // A continuous outer chord carries the triangles below each edge.
        // The exposed flange catches the park color all the way around.
        const float inner=edge-.76f,outer=edge-.10f;
        band({inner,-depth+.24f},{outer,-depth+.24f},chord);
        band({outer,-depth+.24f},{outer,-depth-.15f},chord);
        band({outer,-depth-.15f},{outer,-depth-.27f},enamel);
        band({outer,-depth-.27f},{inner,-depth-.27f},fascia);
        band({inner,-depth-.27f},{inner,-depth+.24f},chord);
    }

    // Every rib sits in the local tangent plane and keys into the underside.
    // The braces land inside the rib ends and the opposite chord at mid-bay.
    for (int i=0;i<count;i+=steps) {
        const Frame& f=sections[i];
        const Frame& mid=sections[i+steps/2];
        const Frame& next=sections[i+steps];
        if (i) {
            Geo rib=g.local(f);
            rib.box({0,0,soffit-.19f},{.32f,2*edge-.24f,.48f},steelwork);
            if (!detail) rib.box({0,0,soffit-.43f},{.52f,2*edge-.20f,.085f},chord);
        }
        for (float side:{-1.f,1.f}) {
            const float y=side*(edge-.43f);
            const V3 joint=mid.point({0,y,-depth});
            const int sides=detail ? 4 : 6;
            for (const Frame* end:{&f,&next}) {
                g.tube(end->point({0,y,soffit-.16f}),joint,.155f,brace,sides,false);
            }
        }
    }
}

} // namespace night
