#include "NSMesh.h"

namespace night {
namespace {

void rampGantry(Geo gate,const City& city,float span,bool bridge,int detail) {
    constexpr Mat enamel{0x364751,.33f,.44f},metal=steel(0x95a4aa,.39f);
    constexpr float level=7.78f;
    const V3 beam{0,0,level},size{.32f,span+.32f,.28f};
    const V3 panel{-.27f,0,level};
    gate.roof(beam,size);
    gate.roof(panel,{.54f,5.4f,1.74f});
    for (float side:{-1.f,1.f}) {
        const float y=side*.5f*span;
        // The bridge plates sit on the rail caps. On land each post has
        // its own footing just beyond the asphalt shoulder.
        const V3 foot=gate.frame.point({0,y,0});
        const float base=bridge ? .86f : city.landHeight(foot.xy())-foot.z-.06f;
        const float width=bridge ? .29f : .40f;
        Geo post=gate.local({0,y,base});
        const float height=level-base;
        if (post.fixture({.42f,width},height)) continue;
        post.box({0,0,.09f},{.42f,width,.18f},metal);
        post.cone({0,0,.18f},{0,0,height},.14f,.11f,enamel,detail ? 6 : 10,false);
        if (detail) continue;
        post.box({0,0,height-.19f},{.30f,.30f,.12f},enamel);
        post.beam({0,0,height-.91f},{0,-side*1.15f,height},.10f,.12f,metal);
    }
    if (gate.mesh.fixturesOnly()) return;
    gate.box(beam,size,metal);
    rampPanel(gate.local(panel),detail);
}

} // namespace

void rampSigns(Tile& out,const City& city,const Cell& cell,int detail) {
    for (const Jump& j:Jumps) {
        if (j.startZ>Shelf) continue; // Elevated exits have their own mast on the fork.
        const bool tide=&j==&Jumps[0],ferry=&j==&Jumps[2];
        // Use deck joints on the bridges and leave the street turns open.
        const float s=(tide ? 12.f : ferry ? 10.f : 14.f)-j.runup;
        const V2 p=j.at(s).xy();
        if (cellCoord(p.x)!=cell.x || cellCoord(p.y)!=cell.y) continue;

        float z,span;
        if (tide || ferry) {
            float lo,hi,slope;
            if (!j.extension(city,s,lo,hi,z,slope)) continue;
            span=hi-lo-(tide ? .47f : .32f);
        } else {
            z=city.landHeight(p);
            span=j.width+1.9f;
        }
        Geo gate{out.mesh,pose({p,z},heading(j.direction))};
        rampGantry(gate,city,span,tide || ferry,detail);
    }
}

} // namespace night
