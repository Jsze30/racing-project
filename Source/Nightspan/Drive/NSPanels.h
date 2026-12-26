#pragma once
#include "NSCoachwork.h"

namespace night {

// The trim and the tools that street cars, buses and trucks share.
constexpr Mat Gap{0x07080a,.85f,0,0,Surface::Paint}; // Between two panels.
constexpr Mat Plastic{0x1b1e21,.62f,.05f};
constexpr Mat Black{0x0b0d0f,.30f,.2f}; // Gloss trim around the glass.
constexpr Mat Hollow{0x0a0b0d,.92f};
constexpr Mat Bright=steel(0xc9ced1,.20f);
constexpr Mat Smoke{0x10181f,.16f,.04f,.05f,Surface::Glass}; // A window from afar.
constexpr Mat clear(std::uint8_t dark) {
    Mat m{0x0c1412,.05f,0,0,Surface::Pane};
    m.shelter=dark;
    return m;
}
constexpr Mat Lining{0x1b1c1e,.88f}, Cloth{0x2b2c2f,.92f}, Dash{0x141517,.70f};

struct Column {float s,low;}; // A line from the sill to the top edge, and where it starts above a wheel.

// A smooth surface over a grid. Every cell has its own finish, or is left open. Neighbours with one finish share their corners.
// One row of cells may be a ledge, with a hard edge above and below.
template<class Level,class Surface,class Finish>
void sheet(Geo g,std::span<const Column> columns,int rows,Level level,Surface surface,Finish finish,int ledge=-9) {
    const int n=int(columns.size());
    const auto cell=[&](int i,int j) {return std::size_t(i*(rows+1)+j);};
    std::vector<float> heights(cell(n,0));
    for (int i=0;i<n;++i) for (int j=0;j<=rows;++j) heights[cell(i,j)]=level(columns[i],j);
    struct Weld {Mat m; int side; std::vector<int> at;}; // Below, on or above the ledge.
    std::vector<Weld> welds;
    const auto corner=[&](int i,int j,const Mat& m,int row) {
        const int part=ledge<0 ? 0 : (row>ledge)-(row<ledge);
        auto weld=std::find_if(welds.begin(),welds.end(),[&](const Weld& w) {
            return w.side==part && w.m.color==m.color && w.m.surface==m.surface && w.m.rough==m.rough && w.m.glow==m.glow;});
        if (weld==welds.end()) {
            welds.push_back({m,part,std::vector<int>(heights.size(),-1)});
            weld=welds.end()-1;
        }
        int& index=weld->at[cell(i,j)];
        if (index<0) {
            const float s=columns[i].s,z=heights[cell(i,j)];
            constexpr float e=.003f;
            // At a hard edge only its own side counts.
            const bool edge=j==ledge || j==ledge+1, below=edge && row<j;
            const V3 along=surface(s+e,z)-surface(s-e,z), up=surface(s,below ? z : z+e)-surface(s,edge && !below ? z : z-e);
            index=int(g.vertex(surface(s,z),cross(unit(along),unit(up)),{1,0},m));
        }
        return std::uint32_t(index);
    };
    for (int i=0;i+1<n;++i) {
        if (columns[i+1].s-columns[i].s<1.e-5f) continue;
        for (int j=0;j<rows;++j) {
            const bool left=heights[cell(i,j+1)]-heights[cell(i,j)]>1.e-5f, right=heights[cell(i+1,j+1)]-heights[cell(i+1,j)]>1.e-5f;
            if (!left && !right) continue;
            const Mat* m=finish(i,j);
            if (!m) continue;
            const auto a=corner(i,j,*m,j),b=corner(i+1,j,*m,j);
            if (right) g.face(a,b,corner(i+1,j+1,*m,j));
            if (left) g.face(a,corner(i+1,j+1,*m,j),corner(i,j+1,*m,j));
        }
    }
}

// A flat piece whose lit side looks toward a point.
inline void plate(Geo g,V3 a,V3 b,V3 c,V3 d,V3 toward,Mat m) {
    if (dot(cross(b-a,c-a)+cross(c-a,d-a),toward-a)<0) g.quad(d,c,b,a,m);
    else g.quad(a,b,c,d,m);
}

// Rings of one profile around the axle, from outside to inside. The axle is Y, outboard is positive.
// Neighbours share a ring unless the profile has a crease at every corner.
inline void lathe(Geo g,std::span<const V2> profile,int sides,Mat m,float crease=0) {
    const std::size_t n=profile.size();
    const auto across=[&](std::size_t i) {return unit(V2{profile[i].y-profile[i+1].y,profile[i+1].x-profile[i].x});}; // Radius and offset.
    const auto ring=[&](std::size_t i,V2 normal) {
        const auto first=std::uint32_t(g.mesh.vertices.size());
        for (int k=0;k<=sides;++k) {
            const V2 d=dir(Tau*float(k%sides)/float(sides));
            g.vertex({d.x*profile[i].x,profile[i].y,d.y*profile[i].x},{d.x*normal.x,normal.y,d.y*normal.x},{float(k)/float(sides),float(i%2)},m);
        }
        return first;
    };
    std::uint32_t last=0;
    for (std::size_t i=0;i+1<n;++i) {
        const V2 here=across(i);
        if (crease>0) last=ring(i,here);
        else if (!i) last=ring(0,here);
        const auto next=ring(i+1,crease>0 || i+2==n ? here : unit(here+across(i+1),here));
        for (int k=0;k<sides;++k) {
            const auto a=last+std::uint32_t(k),p=next+std::uint32_t(k);
            g.face(a,a+1,p+1);
            g.face(a,p+1,p);
        }
        last=next;
    }
}

inline void words(Geo g,V3 p,V3 n,std::string_view line,float height,Mat m) {g.text(p,cross(n,Up),Up,line,height,m);}

// A painted name: dark on light skins, on dark ones light enough to read by day.
inline Mat lettering(RGB skin) {
    const bool pale=(skin>>16&255)*3+(skin>>8&255)*6+(skin&255)>1150;
    return pale ? Mat{0x1b2730,.6f} : Mat{0xf4eedd,.6f,0,2.3f};
}

} // namespace night
