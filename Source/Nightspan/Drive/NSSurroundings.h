#pragma once
#include "NSMesh.h"
#include <memory>

namespace night {

// What a finished tile throws back, in blocks of 4 m. Meant for the thread that builds the tile.
struct LitTile {
    static constexpr float Block=4,Floor=-32; // Blocks and the 2 m sites in them start at this height.
    static constexpr int Across=32,High=64;   // Blocks in a cell.
    struct Piece {
        std::int16_t x=0,y=0,z=0; // Block on the grid of the whole city.
        std::uint8_t solid=0;     // One bit for each of its eight sites that stops a ray.
        float area=0;
        V3 color{},normal{},glow{}; // Sums over the area.
    };
    int x=0,y=0;
    std::vector<Piece> pieces; // Some lie in the cells around it.
    std::vector<Lamp> lamps;
};
std::shared_ptr<const LitTile> litTile(std::span<const Mesh> parts,std::span<const Lamp> lamps,int x,int y);

struct SkyLight {
    V3 sun{0,0,1},direct{}; // Toward the sun or moon, and what a surface facing it gets, in lux.
    V3 sky{};               // Radiance of the open sky.
    float lamps=1;          // Share of the street lamps that is lit.
};

// Light that comes from the city and not from a lamp or the sky, on a grid around the driver. It follows from short rays
// through the blocks of the tiles, a few bricks of the grid at a time, and gets smoother with every pass.
// One thread at a time may work on it.
class Surroundings {
public:
    static constexpr int Side=8; // Points along the edge of a brick.
    static constexpr int BricksAcross=LightAcross/Side,BricksUp=LightUp/Side;
    // What comes back and from where, and what hides the sky: its share of the sphere, its middle, and how it spreads between horizon and zenith.
    struct Point {
        V3 bounce,lean,shut;
        float share=0,spread=0;
        float sun=0; // How much of the light on open ground comes straight from the sun here.
        float open(V3 normal) const { // Part of the sky that a surface sees, as in the material.
            const float up=.5f+.5f*normal.z;
            return 1-sat((share+2*dot(shut,normal)+.625f*(3*normal.z*normal.z-1)*spread)/std::max(.12f,up));
        }
    };
    using Points=std::array<Point,Side*Side*Side>;
    struct Brick {
        int x=0,y=0,z=0; // Place in the texture, in bricks.
        Points points;
    };

    Surroundings();
    void show(std::shared_ptr<const LitTile> tile); // Replaces the one that was there.
    // Works for about that long.
    std::vector<Brick> work(V3 eye,const SkyLight& light,double seconds);
    bool settled(float range) const {return filled>range;} // Every brick within it was worked out at least once.
    float mean() const {return bounce;} // Of what comes back in the neighborhood, for what lies further away.
    float sunlit(const Frame& eye,V3 sun) const; // Share of the road up to 55 m ahead that the sun reaches, most of it close by.

private:
    struct Patch {V3 color,normal,glow,lamps,p;};
    struct Slot {
        int x=0,y=0;
        bool stale=false,arrived=false;
        std::shared_ptr<const LitTile> tile;
        std::vector<std::uint16_t> index;
        std::vector<Patch> patches;
        std::vector<V3> radiance;
        std::array<bool,4*4*LitTile::High/8> used{}; // Bricks with something to light in them.
    };
    struct Site {
        int x=0,y=0,z=0,passes=0,fading=0;
        std::uint32_t stamp=0;
        std::unique_ptr<Points> shown{}; // What the pictures have come to by now, as long as they fade.
    };
    static constexpr int Slots=8;
    std::vector<Slot> slots;
    std::vector<std::array<std::uint64_t,2>> solid; // One column of sites after the other, one bit each.
    std::vector<Point> points; // What the last pass found.
    std::vector<std::uint8_t> known;
    std::vector<Site> sites;
    SkyLight now,before;
    std::uint32_t round=0;
    int nextSlot=0;
    V3 last{};
    float bounce=0;
    float filled=0;

    Slot& slotAt(int x,int y) {return slots[(x&(Slots-1))+(y&(Slots-1))*Slots];}
    void gather(Slot& slot);
    void light(Slot& slot);
    static constexpr int Columns=Slots*LitTile::Across*2;
    static std::size_t column(int x,int y) {return std::size_t(x&(Columns-1))+std::size_t(y&(Columns-1))*Columns;}
    bool blocked(int x,int y,int z) const {return z>=0 && z<LitTile::High*2 && solid[column(x,y)][z>>6]>>(z&63)&1;}
    const V3* trace(V3 from,V3 ray,float reach,bool& hit) const;
    Point& pointAt(int x,int y,int z) {
        return points[(x&(LightAcross-1))+LightAcross*((y&(LightAcross-1))+LightAcross*(z&(LightUp-1)))];
    }
    void copy(int bx,int by,int bz,Points& to);
    void solve(Site& site,int bx,int by,int bz);
};

} // namespace night
