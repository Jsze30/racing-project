#include "NSSurroundings.h"
#include <chrono>
#include <utility>

namespace night {
namespace {

constexpr float SiteSize=LitTile::Block*.5f;
constexpr int SitesHigh=LitTile::High*2;

V3 linear(RGB c) {
    const auto part=[&](int shift) {return std::pow(float((c>>shift)&255)/255.f,2.2f);};
    return {part(16),part(8),part(0)};
}
V3 times(V3 a,V3 b) {return {a.x*b.x,a.y*b.y,a.z*b.z};}
float bright(V3 c) {return c.x*.2126f+c.y*.7152f+c.z*.0722f;}

// Mean reflectance and glow of the finished materials, as a share of the tint and glow of their vertices.
struct Finish {float color,glow;};
constexpr Finish finishOf(Surface s) {
    switch (s) {
        case Surface::Plain: return {1,3.6f};
        case Surface::Asphalt: return {.24f,0};
        case Surface::Concrete: return {.50f,1};
        case Surface::FacadeA: return {.30f,.22f};
        case Surface::FacadeB: return {.12f,.30f};
        case Surface::Metal: return {.65f,1};
        case Surface::Marking: return {.6f,1};
        case Surface::Glass:
        case Surface::Pane: return {.35f,1};
        case Surface::Water: return {.6f,0};
        case Surface::Letters: return {.4f,.8f};
        case Surface::Display: return {.05f,.8f};
        case Surface::Interior: return {.2f,.9f};
        case Surface::Foliage: return {.25f,.2f};
        case Surface::Rock: return {.7f,0};
        default: return {1,1};
    }
}
bool stops(Surface s) {return s!=Surface::Spill && s!=Surface::Shade && s!=Surface::Sky;}

// Evenly spread over the sphere. Every pass turns them.
constexpr int Rays=32,Smooth=24; // For how many passes a brick gets smoother.
constexpr int Fade=12; // Pictures that a change of the light takes, so that nobody sees it happen.
std::array<V3,Rays> rays(std::uint32_t pass) {
    std::array<V3,Rays> out;
    const float turn=float(pass)*2.399963f*.38f,shift=float(mixBits(pass)&255)/255.f;
    for (int i=0;i<Rays;++i) {
        const float z=1-2*(i+.15f+.7f*shift)/Rays,r=std::sqrt(std::max(0.f,1-z*z)),a=i*2.399963f+turn;
        out[i]={r*std::cos(a),r*std::sin(a),z};
    }
    return out;
}

} // namespace

std::shared_ptr<const LitTile> litTile(std::span<const Mesh> parts,std::span<const Lamp> lamps,int x,int y) {
    constexpr int Margin=8,Wide=LitTile::Across+2*Margin;
    auto tile=std::make_shared<LitTile>();
    tile->x=x;
    tile->y=y;
    tile->lamps.assign(lamps.begin(),lamps.end());
    std::vector<std::uint32_t> index(std::size_t(Wide)*Wide*LitTile::High);
    std::vector<std::array<std::pair<float,float>,8>> sites; // Area and light of each site.
    const V3 origin{x*CellSize-Margin*LitTile::Block,y*CellSize-Margin*LitTile::Block,LitTile::Floor};
    const auto add=[&](V3 p,V3 n,float area,V3 color,V3 glow) {
        const V3 at=(p-n*.05f-origin)/SiteSize;
        const int sx=int(std::floor(at.x)),sy=int(std::floor(at.y)),sz=int(std::floor(at.z));
        if (sx<0 || sy<0 || sz<0 || sx>=2*Wide || sy>=2*Wide || sz>=SitesHigh) return;
        auto& slot=index[(sx>>1)+Wide*((sy>>1)+std::size_t(Wide)*(sz>>1))];
        if (!slot) {
            tile->pieces.push_back({std::int16_t(x*LitTile::Across-Margin+(sx>>1)),std::int16_t(y*LitTile::Across-Margin+(sy>>1)),std::int16_t(sz>>1)});
            sites.push_back({});
            slot=std::uint32_t(tile->pieces.size());
        }
        LitTile::Piece& piece=tile->pieces[slot-1];
        piece.area+=area;
        piece.color+=color*area;
        piece.normal+=n*area;
        piece.glow+=glow*area;
        auto& site=sites[slot-1][(sx&1)|(sy&1)<<1|(sz&1)<<2];
        site.first+=area;
        site.second+=bright(glow)*area;
    };
    for (const Mesh& mesh:parts) for (std::size_t i=0;i+2<mesh.indices.size();i+=3) {
        const Vertex& a=mesh.vertices[mesh.indices[i]];
        if (!stops(a.mat.surface)) continue;
        V3 p[3]{a.p,mesh.vertices[mesh.indices[i+1]].p,mesh.vertices[mesh.indices[i+2]].p};
        const V3 normal=cross(p[1]-p[0],p[2]-p[0]);
        const float twice=len(normal);
        if (twice<.02f) continue;
        // Rows along the longest edge, so that a long thin face leaves no gaps.
        float edge[3];
        for (int k=0;k<3;++k) edge[k]=len(p[(k+1)%3]-p[k]);
        const int k=int(std::max_element(edge,edge+3)-edge);
        const V3 from=p[k],along=p[(k+1)%3]-from,tip=p[(k+2)%3]-from,n=normal/twice;
        const float height=twice/edge[k];
        const int rows=std::max(1,int(std::ceil(height/1.4f)));
        const Finish finish=finishOf(a.mat.surface);
        const V3 tone=linear(a.mat.color),color=tone*finish.color,glow=tone*(a.mat.glow*finish.glow);
        for (int row=0;row<rows;++row) {
            const float t=(row+.5f)/rows,width=edge[k]*(1-t);
            const int steps=std::max(1,int(std::ceil(width/1.4f)));
            const float area=width*height/rows/steps;
            for (int s=0;s<steps;++s) add(from+tip*t+along*((1-t)*(s+.5f)/steps),n,area,color,glow);
        }
    }
    for (std::size_t i=0;i<sites.size();++i)
        for (int s=0;s<8;++s)
            if (sites[i][s].first>1.1f || sites[i][s].second>5.f) tile->pieces[i].solid|=std::uint8_t(1<<s);
    return tile;
}

Surroundings::Surroundings()
    : slots(Slots*Slots),solid(std::size_t(Columns)*Columns),points(std::size_t(LightAcross)*LightAcross*LightUp),
      known(points.size()),sites(std::size_t(BricksAcross)*BricksAcross*BricksUp) {
    for (Site& site:sites) site.x=1<<20;
}

void Surroundings::show(std::shared_ptr<const LitTile> tile) {
    const int x=tile->x,y=tile->y;
    Slot& slot=slotAt(x,y);
    if (slot.tile==tile) return;
    slot.arrived=!slot.tile || slot.x!=x || slot.y!=y;
    slot.x=x;
    slot.y=y;
    slot.tile=std::move(tile);
    for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx)
        if (Slot& around=slotAt(x+dx,y+dy); around.tile && around.x==x+dx && around.y==y+dy) around.stale=true;
}

void Surroundings::gather(Slot& slot) {
    slot.stale=false;
    slot.used={};
    const int left=slot.x*LitTile::Across*2,front=slot.y*LitTile::Across*2;
    for (int y=0;y<LitTile::Across*2;++y) std::fill_n(solid.begin()+std::ptrdiff_t(column(left,front+y)),LitTile::Across*2,std::array<std::uint64_t,2>{});
    slot.index.assign(std::size_t(LitTile::Across)*LitTile::Across*LitTile::High,0);
    slot.patches.clear();
    std::vector<float> area;
    std::array<const LitTile*,9> tiles{};
    int count=0;
    for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
        const Slot& around=slotAt(slot.x+dx,slot.y+dy);
        if (around.tile && around.x==slot.x+dx && around.y==slot.y+dy) tiles[count++]=around.tile.get();
    }
    for (const LitTile* tile:std::span{tiles}.first(count)) for (const auto& piece:tile->pieces) {
        const int x=piece.x-slot.x*LitTile::Across,y=piece.y-slot.y*LitTile::Across;
        if (x<0 || y<0 || x>=LitTile::Across || y>=LitTile::Across) continue;
        auto& index=slot.index[x+LitTile::Across*(y+LitTile::Across*piece.z)];
        if (!index) {
            if (slot.patches.size()>=65535) continue;
            slot.patches.push_back({});
            area.push_back(0);
            index=std::uint16_t(slot.patches.size());
            slot.patches.back().p=V3{piece.x+.5f,piece.y+.5f,piece.z+.5f}*LitTile::Block+Up*LitTile::Floor;
            // What lies at the edge of a brick also reads the next one.
            for (int k=0;k<8;++k) {
                const int bx=(x+(k&1 ? 1 : -1))>>3,by=(y+(k&2 ? 1 : -1))>>3,bz=(piece.z+(k&4 ? 1 : -1))>>3;
                if (bx>=0 && bx<4 && by>=0 && by<4 && bz>=0 && bz<LitTile::High/8) slot.used[bx+4*(by+4*bz)]=true;
            }
        }
        Patch& patch=slot.patches[index-1];
        area[index-1]+=piece.area;
        patch.color+=piece.color;
        patch.normal+=piece.normal;
        patch.glow+=piece.glow;
        for (int s=0;s<8;++s) if (piece.solid>>s&1) {
            const int z=piece.z*2+(s>>2);
            solid[column(left+x*2+(s&1),front+y*2+(s>>1&1))][z>>6]|=std::uint64_t(1)<<(z&63);
        }
    }
    for (std::size_t i=0;i<area.size();++i) {
        Patch& patch=slot.patches[i];
        patch.color=patch.color/area[i];
        patch.glow=patch.glow/area[i];
        patch.normal=unit(patch.normal,Up);
    }
    for (const LitTile* tile:std::span{tiles}.first(count)) for (const Lamp& lamp:tile->lamps) {
        const float spread=lamp.cone>0 ? std::cos(radians(lamp.cone)) : -1.f;
        const V3 power=linear(lamp.color)*(lamp.power/(Tau*(1-spread)));
        const auto range=[&](float at,int cell) {
            const float low=(at-lamp.radius)/LitTile::Block-cell,high=(at+lamp.radius)/LitTile::Block-cell;
            return std::pair{std::max(0,int(std::floor(low))),int(std::floor(high))};
        };
        const auto [x0,x1]=range(lamp.p.x,slot.x*LitTile::Across);
        const auto [y0,y1]=range(lamp.p.y,slot.y*LitTile::Across);
        const auto [z0,z1]=range(lamp.p.z-LitTile::Floor,0);
        for (int z=z0;z<=std::min(z1,LitTile::High-1);++z) for (int y=y0;y<=std::min(y1,LitTile::Across-1);++y)
            for (int x=x0;x<=std::min(x1,LitTile::Across-1);++x) {
                const auto index=slot.index[x+LitTile::Across*(y+LitTile::Across*z)];
                if (!index) continue;
                Patch& patch=slot.patches[index-1];
                const V3 to=patch.p-lamp.p;
                const float far=std::max(2.f,len(to)),facing=-dot(to,patch.normal)/far;
                if (far>lamp.radius || facing<=0) continue;
                const float cone=lamp.cone>0 ? smooth(spread,lerp(spread,1.f,.4f),dot(to,lamp.direction)/far) : 1.f;
                const float edge=1-std::pow(far/lamp.radius,4.f);
                patch.lamps+=power*(cone*facing*edge*edge/(far*far));
            }
    }
    slot.radiance.resize(slot.patches.size());
    for (std::size_t i=0;i<slot.patches.size();++i) slot.radiance[i]=slot.patches[i].glow;
}

const V3* Surroundings::trace(V3 from,V3 ray,float reach,bool& hit) const {
    // One site further along the longest axis with every step. Whole numbers and no choices keep this quick.
    constexpr float One=65536;
    const float longest=std::max({std::abs(ray.x),std::abs(ray.y),std::abs(ray.z)});
    const V3 at=(from-Up*LitTile::Floor)*(One/SiteSize),step=ray*(One/longest);
    int x=int(at.x),y=int(at.y),z=int(at.z);
    int dx=int(step.x),dy=int(step.y),dz=int(step.z);
    hit=false;
    // Twice as far with every step from 70 m on, where only whole buildings count.
    const int near=int(70*longest/SiteSize),all=int(reach*longest/SiteSize);
    for (int n=0,steps=std::min(all,(all+near)/2);n<steps;++n) {
        if (n==near) {
            dx*=2;
            dy*=2;
            dz*=2;
        }
        x+=dx;
        y+=dy;
        z+=dz;
        if (unsigned(z)>=unsigned(SitesHigh)<<16) return nullptr;
        if (!(solid[column(x>>16,y>>16)][z>>22]>>(z>>16&63)&1)) continue;
        hit=true;
        const Slot& slot=slots[((x>>22)&(Slots-1))+((y>>22)&(Slots-1))*Slots];
        const auto index=slot.index[(x>>17&31)+LitTile::Across*((y>>17&31)+LitTile::Across*(z>>17))];
        return index ? &slot.radiance[index-1] : nullptr;
    }
    return nullptr;
}

float Surroundings::sunlit(const Frame& eye,V3 sun) const {
    int free=0,count=0;
    for (float ahead:{4.f,7.f,10.f,14.f,18.f,23.f,30.f,40.f,55.f}) for (float side:{-4.f,4.f}) {
        bool hit;
        trace(eye.point({ahead,side,1.5f}),sun,220,hit);
        free+=!hit;
        ++count;
    }
    return float(free)/count;
}

void Surroundings::light(Slot& slot) {
    for (std::size_t i=0;i<slot.patches.size();++i) {
        const Patch& patch=slot.patches[i];
        const V3 out=patch.p+patch.normal*3.2f;
        V3 falls{};
        float lamps=now.lamps;
        if (const float facing=dot(patch.normal,now.sun); facing>0 && bright(now.direct)>.01f) {
            bool hit;
            trace(out,now.sun,220,hit);
            if (!hit) falls+=now.direct*facing;
        }
        V3 around=now.sky;
        const int x=int(std::floor(out.x/LightStep)),y=int(std::floor(out.y/LightStep)),z=int(std::floor(out.z/LightStep));
        const Site& site=sites[((x>>3)&(BricksAcross-1))+BricksAcross*(((y>>3)&(BricksAcross-1))+BricksAcross*((z>>3)&(BricksUp-1)))];
        if (site.x==x>>3 && site.y==y>>3 && site.z==z>>3) {
            const Point& point=pointAt(x,y,z);
            // Lamps under a roof or in a tunnel burn all day.
            lamps=lerp(1.f,lamps,smooth(.05f,.3f,1-2*point.share));
            around=now.sky*(point.open(patch.normal)*(.5f+.5f*patch.normal.z))+point.bounce*std::max(0.f,1+2*dot(point.lean,patch.normal));
        }
        slot.radiance[i]=times(patch.color,(falls+patch.lamps*lamps)/Pi+around)+patch.glow;
    }
}

void Surroundings::copy(int bx,int by,int bz,Points& to) {
    for (int k=0;k<Side;++k) for (int j=0;j<Side;++j) for (int i=0;i<Side;++i) to[i+Side*(j+Side*k)]=pointAt(bx*Side+i,by*Side+j,bz*Side+k);
}

void Surroundings::solve(Site& site,int bx,int by,int bz) {
    const bool moved=site.x!=bx || site.y!=by || site.z!=bz;
    if (moved) site={bx,by,bz};
    else if (!site.shown) copy(bx,by,bz,*(site.shown=std::make_unique<Points>()));
    // Neighbors look in different directions, so that what each of them misses averages out between them.
    std::array<std::array<V3,Rays>,8> directions;
    for (std::uint32_t i=0;i<8;++i) directions[i]=rays(std::uint32_t(site.passes)*8u+i);
    const float keep=float(std::min(site.passes,Smooth));
    const float direct=bright(now.direct)*std::max(0.f,now.sun.z)/Pi*(1-now.lamps),sunny=direct/std::max(1e-6f,direct+bright(now.sky));
    std::array<int,Side*Side*Side> shut;
    int inside=0;
    for (int k=0;k<Side;++k) for (int j=0;j<Side;++j) for (int i=0;i<Side;++i) {
        const int x=bx*Side+i,y=by*Side+j,z=bz*Side+k;
        V3 p{(x+.5f)*LightStep,(y+.5f)*LightStep,(z+.5f)*LightStep};
        const auto taken=[&](V3 q) {
            return blocked(int(std::floor(q.x/SiteSize)),int(std::floor(q.y/SiteSize)),int(std::floor((q.z-LitTile::Floor)/SiteSize)));
        };
        const std::size_t slot=std::size_t(&pointAt(x,y,z)-points.data());
        // A point between two sites belongs to the open one of its eight.
        bool open=false;
        for (int c=0;c<8 && !open;++c) {
            const V3 q=p+V3{c&1 ? 1.f : -1.f,c&2 ? 1.f : -1.f,c&4 ? -1.f : 1.f};
            if (!taken(q)) {
                p=q;
                open=true;
            }
        }
        known[slot]=open;
        if (!open) {
            shut[inside++]=i|j<<4|k<<8;
            continue;
        }
        Point sum;
        for (V3 ray:directions[std::size_t((i&1)|(j&1)<<1|(k&1)<<2)]) {
            bool hit;
            const V3* light=trace(p,ray,250,hit);
            if (!hit) continue;
            if (ray.z>0) {
                sum.share+=1;
                sum.shut+=ray;
                sum.spread+=1.5f*ray.z*ray.z-.5f;
            }
            if (!light) continue;
            sum.bounce+=*light;
            sum.lean+=ray*bright(*light);
        }
        Point& point=points[slot];
        const float t=1/(keep+1);
        const float was=bright(point.bounce),is=bright(sum.bounce)/Rays;
        const V3 lean=lerp(point.lean*was,sum.lean/Rays,t);
        point.bounce=lerp(point.bounce,sum.bounce/Rays,t);
        point.lean=lean/std::max(1e-6f,lerp(was,is,t));
        point.share=lerp(point.share,sum.share/Rays,t);
        point.shut=lerp(point.shut,sum.shut/Rays,t);
        point.spread=lerp(point.spread,sum.spread/Rays,t);
        if (sunny>.01f) trace(p,now.sun,220,open);
        point.sun=lerp(point.sun,open ? 0.f : sunny,t);
    }
    // Points inside a wall take after the open ones next to them, so that none of its darkness leaks out.
    for (int n=0;n<inside;++n) {
        const int x=bx*Side+(shut[n]&15),y=by*Side+(shut[n]>>4&15),z=bz*Side+(shut[n]>>8);
        Point sum;
        int count=0;
        for (int dz=-1;dz<=1;++dz) for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
            const Point& point=pointAt(x+dx,y+dy,z+dz);
            if (!known[std::size_t(&point-points.data())]) continue;
            sum.bounce+=point.bounce;
            sum.lean+=point.lean;
            sum.shut+=point.shut;
            sum.share+=point.share;
            sum.spread+=point.spread;
            sum.sun+=point.sun;
            ++count;
        }
        const float share=count ? 1.f/count : 0.f;
        pointAt(x,y,z)={sum.bounce*share,sum.lean*share,sum.shut*share,sum.share*share,sum.spread*share,sum.sun*share};
    }
    // What appears far out may do so at once.
    site.fading=moved ? 1 : Fade;
    ++site.passes;
    site.stamp=round;
    if (inside==Side*Side*Side) return;
    float light=0,share=0;
    for (int k=0;k<Side;++k) for (int j=0;j<Side;++j) for (int i=0;i<Side;++i) {
        const Point& point=pointAt(bx*Side+i,by*Side+j,bz*Side+k);
        light+=bright(point.bounce);
        share+=2*point.share;
    }
    const float t=(share>8 ? .01f : 0)*(bounce>0 ? 1 : 100);
    bounce=lerp(bounce,light/(Side*Side*Side),t);
}

std::vector<Surroundings::Brick> Surroundings::work(V3 eye,const SkyLight& light,double seconds) {
    const auto start=std::chrono::steady_clock::now();
    const auto spent=[&] {return std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();};
    now=light;
    ++round;
    filled=0;
    // Forget sooner when the hour or the weather has moved on.
    const auto differs=[](float a,float b) {return std::abs(a-b)>.12f*std::max(a,b);};
    if (dot(now.sun,before.sun)<.995f || differs(bright(now.direct),bright(before.direct)) || differs(bright(now.sky),bright(before.sky)) ||
        std::abs(now.lamps-before.lamps)>.1f) {
        before=now;
        for (Site& site:sites) site.passes=std::min(site.passes,3);
    }
    std::vector<Brick> out;
    for (Slot& slot:slots) {
        if (!slot.stale) continue;
        gather(slot);
        this->light(slot);
        // Closer detail hardly changes the light. A tile that was missing does.
        if (std::exchange(slot.arrived,false)) for (Site& site:sites)
            if (std::abs((site.x>>2)-slot.x)<=1 && std::abs((site.y>>2)-slot.y)<=1) site.passes=0;
        if (spent()>seconds) return out;
    }
    for (int i=0;i<2;++i) {
        Slot& slot=slots[nextSlot];
        nextSlot=(nextSlot+1)%(Slots*Slots);
        if (slot.tile) this->light(slot);
    }

    struct Task {float order; int x,y,z;};
    std::vector<Task> tasks;
    constexpr float size=Side*LightStep;
    const int ex=int(std::floor(eye.x/size)),ey=int(std::floor(eye.y/size)),ez=int(std::floor(eye.z/size));
    // Look half a second ahead.
    const V3 step=eye-last,toward=len(step)<4 ? eye+step*30.f : eye;
    last=eye;
    filled=1e6f;
    for (int z=ez-1;z<=ez+2;++z) for (int y=ey-BricksAcross/2;y<ey+BricksAcross/2;++y) for (int x=ex-BricksAcross/2;x<ex+BricksAcross/2;++x) {
        const Site& site=sites[(x&(BricksAcross-1))+BricksAcross*((y&(BricksAcross-1))+BricksAcross*(z&(BricksUp-1)))];
        const V3 middle=V3{x+.5f,y+.5f,z+.5f}*size;
        const Slot& slot=slotAt(x>>2,y>>2);
        const int up=z-int(LitTile::Floor/size);
        const bool used=slot.tile && slot.x==x>>2 && slot.y==y>>2 && up>=0 && up<LitTile::High/8 && slot.used[(x&3)+4*((y&3)+4*up)];
        const float far=std::min(len(middle-eye),len(middle-toward))*(used ? 1.f : 4.f);
        const bool lost=!site.passes || site.x!=x || site.y!=y || site.z!=z;
        if (lost) filled=std::min(filled,far);
        else if (site.passes>Smooth && round-site.stamp<600) continue; // Smooth already. The hour and the weather change slowly.
        // First what is missing, from near to far. After that whatever waits longest, sooner close by.
        tasks.push_back({lost ? far-1e6f : (far+40)/float(1+round-site.stamp),x,y,z});
    }
    std::sort(tasks.begin(),tasks.end(),[](const Task& a,const Task& b) {return a.order<b.order;});
    for (const Task& task:tasks) {
        if (spent()>seconds) break;
        const int x=task.x&(BricksAcross-1),y=task.y&(BricksAcross-1),z=task.z&(BricksUp-1);
        solve(sites[x+BricksAcross*(y+BricksAcross*z)],task.x,task.y,task.z);
    }
    for (int n=0;n<int(sites.size());++n) {
        Site& site=sites[n];
        if (!site.fading) continue;
        const int x=n%BricksAcross,y=n/BricksAcross%BricksAcross,z=n/BricksAcross/BricksAcross;
        Brick& brick=out.emplace_back();
        brick.x=x;
        brick.y=y;
        brick.z=z;
        copy(x,y,z,brick.points);
        if (!site.shown) {
            site.fading=0;
            continue;
        }
        const float t=1.f/site.fading--;
        for (std::size_t i=0;i<brick.points.size();++i) {
            Point& at=(*site.shown)[i];
            const Point& to=brick.points[i];
            brick.points[i]=at={lerp(at.bounce,to.bounce,t),lerp(at.lean,to.lean,t),lerp(at.shut,to.shut,t),lerp(at.share,to.share,t),lerp(at.spread,to.spread,t),lerp(at.sun,to.sun,t)};
        }
        if (!site.fading) site.shown.reset();
    }
    return out;
}

} // namespace night
