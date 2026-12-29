#include "NSPark.h"

namespace night {
namespace {

constexpr float IndexCell=16;

float surface(const ParkLayout& layout,const StuntPark& park,V2 p,V2* slope,float below=1e6f);

V2 indexSize(const StuntPark& park) {return {std::ceil(2*park.half.x/IndexCell),std::ceil(2*park.half.y/IndexCell)};}

float lobeDistance(const ParkPiece::Lobe& lobe,V2 p) {
    const V2 q=lobe.yaw==0 ? p-lobe.at : rotate(p-lobe.at,-lobe.yaw);
    const V2 d{std::abs(q.x)-lobe.core.x+lobe.corner,std::abs(q.y)-lobe.core.y+lobe.corner};
    if (len2(lobe.core)==0) return len(q)-lobe.corner;
    return len(V2{std::max(0.f,d.x),std::max(0.f,d.y)})+std::min(0.f,std::max(d.x,d.y))-lobe.corner;
}

ParkTrack finish(ParkTrack track) {
    if (track.curl.empty()) track.curl.assign(track.line.size(),0.f);
    track.low={1e9f,1e9f,1e9f};
    track.high=-track.low;
    // A curled wall can reach its farthest point between its two edges.
    const float curl=*std::max_element(track.curl.begin(),track.curl.end());
    const int across=std::max(1,int(std::ceil(2*track.half*curl/.2f)));
    for (int i=0;i<int(track.line.size());++i) for (int j=0;j<=across;++j) {
        const V3 p=track.at(i*track.step,lerp(-track.half,track.half,float(j)/across)).origin;
        track.low={std::min(track.low.x,p.x),std::min(track.low.y,p.y),std::min(track.low.z,p.z)};
        track.high={std::max(track.high.x,p.x),std::max(track.high.y,p.y),std::max(track.high.z,p.z)};
    }
    return track;
}

// Even stations along any curve, with the surface normal that belongs to each point.
template<class Curve> ParkTrack sweep(float half,float step,Curve curve) {
    constexpr int fine=4000;
    std::vector<float> arc(fine+1);
    V3 last=curve(0.f).first;
    for (int i=1;i<=fine;++i) {
        const V3 p=curve(float(i)/fine).first;
        arc[i]=arc[i-1]+len(p-last);
        last=p;
    }
    ParkTrack track;
    track.half=half;
    const int count=std::max(2,int(std::lround(arc.back()/step)));
    track.step=arc.back()/count;
    int k=0;
    for (int i=0;i<=count;++i) {
        const float s=track.step*i;
        while (k<fine-1 && arc[k+1]<s) ++k;
        const float t=(k+sat((s-arc[k])/std::max(1.e-6f,arc[k+1]-arc[k])))/fine;
        constexpr float e=.0008f;
        const V3 along=unit(curve(std::min(1.f,t+e)).first-curve(std::max(0.f,t-e)).first);
        const auto [p,up]=curve(t);
        const V3 side=unit(cross(up,along));
        track.line.push_back({p,along,side,cross(along,side)});
    }
    return track;
}

} // namespace

float profileHeight(const Profile& line,float d,float* slope) {
    if (slope) *slope=0;
    if (line.empty()) return 0;
    if (d<=line.front().d) return line.front().z;
    if (d>=line.back().d) return line.back().z;
    std::size_t i=1;
    while (line[i].d<=d) ++i;
    const Knot &a=line[i-1],&b=line[i];
    const float h=b.d-a.d,t=(d-a.d)/h,u=1-t;
    if (slope) *slope=6*t*u*(b.z-a.z)/h+u*(1-3*t)*a.out+t*(3*t-2)*b.in;
    return a.z*(1+2*t)*u*u+b.z*t*t*(3-2*t)+h*t*u*(u*a.out-t*b.in);
}

Profile operator+(Profile a,const Profile& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    const Knot end=a.back(),start=b.front();
    const float d=end.d-start.d,z=end.z-start.z;
    a.back().out=start.out;
    for (std::size_t i=1;i<b.size();++i) {
        Knot k=b[i];
        k.d+=d;
        k.z+=z;
        a.push_back(k);
    }
    return a;
}

Profile straight(std::initializer_list<V2> points) {
    Profile line;
    for (V2 p:points) line.push_back({p.x,p.y});
    for (std::size_t i=1;i<line.size();++i) {
        const float run=line[i].d-line[i-1].d;
        line[i-1].out=line[i].in=run>0 ? (line[i].z-line[i-1].z)/run : 0;
    }
    return line;
}

static Profile arc(float radius,float a,float b,float sign) { // The angle of the surface runs from a to b.
    Profile line;
    const int n=std::max(2,int(std::ceil(std::abs(b-a)/.22f)));
    for (int i=0;i<=n;++i) {
        const float t=lerp(a,b,float(i)/n);
        line.push_back({sign*radius*(std::sin(t)-std::sin(a)),sign*radius*(std::cos(a)-std::cos(t)),std::tan(t)});
    }
    return line;
}
Profile curveUp(float radius,float slope) {return arc(radius,0,std::atan(slope),1);}
Profile curveOver(float radius,float slope) {return arc(radius,std::atan(slope),0,-1);}

Profile reversed(const Profile& line) {
    Profile back;
    const float end=line.empty() ? 0 : line.back().d;
    for (auto k=line.rbegin();k!=line.rend();++k) back.push_back({end-k->d,k->z,-k->out,-k->in});
    return back;
}

Profile kicker(float length,float height,float slope) {
    // A curved foot runs into a straight face, so the last metres throw a car straight.
    const float foot=clamp(2*(length-height/slope),.05f*length,length);
    if (foot>=length) return {{0,0},{length,height,slope}};
    return {{0,0},{foot,.5f*slope*foot,slope},{length,height,(height-.5f*slope*foot)/(length-foot)}};
}

Profile lip(float length,float height,float slope) {
    Profile back=curveUp(.6f*height,1);
    const float rest=height-back.back().z;
    return kicker(length,height,slope)+reversed(back+straight({{0,0},{rest,rest}}));
}

Profile quarter(float radius,float slope,float deck) {
    Profile line=curveUp(radius,slope);
    line.back().out=0;
    line.push_back({line.back().d+deck,line.back().z});
    return line;
}

Profile climb(float height,float slope,float radius) {
    Profile foot=curveUp(radius,slope);
    const float bends=2*foot.back().z;
    if (bends>=height) { // No room for a straight part.
        const float cut=std::acos(1-.5f*height/radius);
        slope=std::tan(cut);
        return curveUp(radius,slope)+curveOver(radius,slope);
    }
    return foot+straight({{0,0},{(height-bends)/slope,height-bends}})+curveOver(radius,slope);
}

ParkPiece runPiece(V2 at,float yaw,float width,Profile line,Skin skin) {
    ParkPiece piece;
    piece.at=at;
    piece.yaw=yaw;
    piece.width=width;
    piece.line=std::move(line);
    piece.skin=skin;
    return piece;
}

ParkPiece block(V2 middle,float yaw,V2 size,float height,Skin skin) {
    return runPiece(middle-dir(yaw)*(.5f*size.x),yaw,size.y,{{0,height},{size.x,height}},skin);
}

ParkPiece hipped(ParkPiece piece,float slope,float height) {
    piece.across=climb(height,slope,3);
    return piece;
}

ParkPiece ledge(V2 middle,float yaw,V2 top,float height,float slope,Skin skin,std::uint32_t accent) {
    const Profile side=climb(height,slope,3);
    const float foot=side.back().d;
    ParkPiece piece=hipped(runPiece(middle-dir(yaw)*(.5f*top.x+foot),yaw,top.y+2*foot,box(top.x,height,3,slope),skin),slope,height);
    piece.accent=accent;
    return piece;
}

Profile table(float up,float height,float slope,float top,float down) {
    const float radius=std::min(24.f,.9f*height/(down*down)),drop=.5f*radius*down*down;
    return kicker(up,height,slope)+straight({{0,0},{top,0},{top+(height-drop)/down,drop-height}})+Profile{{0,0,-down},{radius*down,-drop,0}};
}

Profile box(float length,float height,float radius,float slope) {
    const Profile face=climb(height,slope,radius);
    return face+straight({{0,0},{length,0}})+reversed(face);
}

Profile spine(float radius,float slope,float top) {
    const Profile side=curveUp(radius,slope);
    return side+straight({{0,0},{top,0}})+reversed(side);
}

Profile rollers(int count,float pitch,float height) {
    Profile line{{0,0}};
    for (int i=0;i<count;++i) {
        const float at=pitch*float(i);
        line.push_back({at+.25f*pitch,.5f*height,Pi*height/pitch});
        line.push_back({at+.5f*pitch,height});
        line.push_back({at+.75f*pitch,.5f*height,-Pi*height/pitch});
        line.push_back({at+pitch,0});
    }
    return line;
}

ParkPiece barrelRamp(V2 at,float yaw,float way,std::uint32_t accent) {
    ParkPiece piece=runPiece(at,yaw,11,lip(22,3.8f,.46f),Skin::Painted);
    piece.twist=-.6f*way; // The left side stands high to roll it over to the right.
    piece.accent=accent;
    piece.label="BARREL ROLL";
    return piece;
}

ParkPiece bowl(V2 at,std::vector<ParkPiece::Lobe> lobes,float radius,float slope,float deck,float outer) {
    ParkPiece piece;
    piece.shape=ParkPiece::Shape::Ring;
    piece.at=at;
    piece.lobes=std::move(lobes);
    piece.blend=3;
    const Profile wall=quarter(radius,slope,deck);
    piece.line=wall+reversed(climb(wall.back().z,outer,5));
    const float rim=curveUp(radius,slope).back().d; // The lobes draw the coping.
    for (Knot& k:piece.line) k.d-=rim;
    return piece;
}

ParkPiece mound(V2 at,float height,float slope,float top) {
    ParkPiece piece;
    piece.shape=ParkPiece::Shape::Ring;
    piece.at=at;
    piece.lobes={{{},{},top,0}};
    piece.line=reversed(climb(height,slope,6));
    return piece;
}

ParkPiece donut(V2 at,float radius,float height,float slope) {
    ParkPiece piece=mound(at,height,slope,radius);
    const Profile out=piece.line;
    piece.line=reversed(out)+out;
    for (Knot& k:piece.line) k.d-=out.back().d;
    return piece;
}

ParkPiece volcano(V2 at,float height,float slope,float top,float crater) {
    ParkPiece piece;
    piece.shape=ParkPiece::Shape::Ring;
    piece.at=at;
    piece.lobes={{{},{},top,0}};
    Profile inside{{-.75f*top,height-crater},{0,height,1.5f*crater/top*1.6f,0}};
    piece.line=inside+straight({{0,0},{1.5f,0}})+reversed(climb(height,slope,7));
    return piece;
}

ParkPiece berm(V2 middle,float yaw,float radius,float sweep,float width,float height) {
    ParkPiece piece;
    piece.shape=ParkPiece::Shape::Ring;
    piece.at=middle;
    piece.yaw=yaw;
    piece.sweep=sweep;
    piece.fade=10;
    piece.lobes={{{},{},radius,0}};
    piece.line=Profile{{0,0},{width,height,2*height/width,0}}+straight({{0,0},{2,0}})+reversed(climb(height,.7f,3));
    return piece;
}

float ParkPiece::outline(V2 p) const {
    float d=1e9f;
    for (const Lobe& lobe:lobes) {
        const float next=lobeDistance(lobe,p);
        if (blend>0 && d<1e8f) {
            const float h=sat(.5f+.5f*(d-next)/blend);
            d=lerp(d,next,h)-blend*h*(1-h);
        } else d=std::min(d,next);
    }
    return d;
}

int ParkPiece::nearest(V2 p) const {
    return int(std::min_element(lobes.begin(),lobes.end(),[&](const Lobe& a,const Lobe& b) {return lobeDistance(a,p)<lobeDistance(b,p);})-lobes.begin());
}

float ParkPiece::reach() const {
    if (shape==Shape::Run) return std::hypot(std::max(std::abs(line.front().d),std::abs(line.back().d)),.5f*width);
    float far=0;
    for (const Lobe& lobe:lobes) far=std::max(far,len(lobe.at)+std::max(lobe.corner,len(lobe.core)));
    return far+std::max(0.f,line.back().d)+blend;
}

bool ParkPiece::height(V2 p,float& z,V2* slope) const {
    const V2 q=local(p);
    if (shape==Shape::Run) {
        const float side=.5f*width-std::abs(q.y);
        if (q.x<line.front().d || q.x>line.back().d || side<0) return false;
        float grade;
        const float middle=profileHeight(line,q.x,&grade);
        z=under(q.y)+middle*tilt(q.y);
        V2 fall{grade*tilt(q.y),2*middle*twist/width};
        if (!floor.empty()) {
            float climb;
            profileHeight(floor,q.y+.5f*width,&climb);
            fall.y+=climb;
        }
        if (!across.empty()) {
            float hip;
            const float limit=base+profileHeight(across,side,&hip);
            if (limit<z) {
                z=limit;
                fall={0,q.y<0 ? hip : -hip};
            }
        }
        if (slope) *slope=rotate(fall,yaw);
        return true;
    }
    float share=1;
    V2 trim{};
    const float angle=std::abs(heading(q));
    if (sweep<Pi) {
        const float room=len(q)*std::sin(clamp(sweep-angle,-.5f*Pi,.5f*Pi));
        if (angle>sweep) return false;
        if (fade>0) {
            const float t=sat(room/fade);
            share=t*t*(3-2*t);
            if (t<1) trim=(q.y<0 ? 1.f : -1.f)*right(unit(q))*(6*t*(1-t)/fade);
        }
    }
    const float d=outline(q);
    if (d>line.back().d) return false;
    float grade;
    const float h=profileHeight(line,d,&grade);
    z=base+h*share;
    if (slope) {
        constexpr float e=.05f;
        const V2 out=unit(V2{outline(q+V2{e,0})-outline(q-V2{e,0}),outline(q+V2{0,e})-outline(q-V2{0,e})});
        *slope=rotate(out*(grade*share)+trim*h,yaw);
    }
    return true;
}

Frame ParkTrack::middle(float s) const {
    const float x=clamp(s/step,0.f,float(line.size()-1));
    const int i=std::min(int(x),int(line.size())-2);
    const float t=x-i,u=1-t;
    const Frame &a=line[i],&b=line[i+1];
    // The ends of each stretch keep their own direction, so nothing kinks at a station.
    const V3 p=a.origin*((1+2*t)*u*u)+b.origin*(t*t*(3-2*t))+(a.x*u-b.x*t)*(step*t*u);
    const V3 along=unit(a.origin*(-6*t*u/step)+b.origin*(6*t*u/step)+a.x*(u*(1-3*t))+b.x*(t*(3*t-2)));
    const V3 side=unit(cross(lerp(a.z,b.z,t),along));
    return {p,along,side,cross(along,side)};
}

float ParkTrack::curlAt(float s) const {
    const float x=clamp(s/step,0.f,float(curl.size()-1));
    const int i=std::min(int(x),int(curl.size())-2);
    return lerp(curl[i],curl[i+1],x-i);
}

Frame ParkTrack::at(float s,float side) const {
    Frame f=middle(s);
    const float k=curlAt(s),across=side-foot;
    if (k<1.e-5f || (foot!=0 && across<0)) {
        f.origin+=f.y*across;
        return f;
    }
    const float sn=std::sin(k*across),cs=std::cos(k*across);
    return {f.origin+f.y*(sn/k)+f.z*((1-cs)/k),f.x,f.y*cs+f.z*sn,f.z*cs-f.y*sn};
}

void ParkTrack::alignAxles(Frame& axes,const Frame& on,float s,float side,float wheelbase) const {
    const float halfBase=.5f*wheelbase;
    if (curlAt(s+halfBase)==curlAt(s-halfBase)) return;
    // Across a flare the axles can be at different heights even with the nose straight ahead.
    const V3 chord=at(s+halfBase,side).origin-at(s-halfBase,side).origin;
    const float slope=dot(chord,on.z)/std::max(.01f,dot(chord,on.x));
    axes.x=unit(axes.x+on.z*(slope*dot(axes.x,on.x)),axes.x);
    axes.z=unit(on.z-on.x*slope,on.z);
    axes.y=cross(axes.z,axes.x);
}

bool ParkTrack::near(V3 p,float reach) const {
    return p.x>=low.x-reach && p.y>=low.y-reach && p.z>=low.z-reach &&
           p.x<=high.x+reach && p.y<=high.y+reach && p.z<=high.z+reach;
}

bool ParkTrack::find(V3 p,float& s,float& side,float reach) const {
    if (!near(p,reach)) return false;
    // Left of the Wave's foot, the apron is below the circle's centre and the overhanging crest is above it.
    const auto flat=[&](float k,float across,float up) {return k<1.e-5f || (foot!=0 && across<0 && up*k<1);};
    float best=1e9f;
    if (s<0) for (std::size_t i=0;i<line.size();++i) {
        const float k=curl[i];
        // In a pipe the wall matters and not the bottom.
        const V3 gap=p-line[i].origin;
        const float along=std::abs(dot(gap,line[i].x));
        const float up=dot(gap,line[i].z),across=dot(gap,line[i].y);
        const float off=flat(k,across,up) ? std::hypot(up,std::max(0.f,std::abs(foot+across)-half))
                                         : std::abs(std::hypot(across,1/k-up)-1/k);
        if (along+off<best) {
            best=along+off;
            s=step*float(i);
        }
    }
    if (s<0) return false;
    for (int i=0;i<3;++i) {
        const Frame f=middle(s);
        s=clamp(s+dot(p-f.origin,f.x),0.f,length());
    }
    const Frame f=middle(s);
    const float k=curlAt(s);
    const V3 gap=p-f.origin;
    const float up=dot(gap,f.z),across=dot(gap,f.y);
    if (flat(k,across,up)) side=foot+across;
    else {
        float angle=std::atan2(across*k,1-up*k);
        if (foot!=0 && angle<0) angle+=Tau;
        side=foot+angle/k;
    }
    const Frame on=at(s,side);
    return std::abs(side)<=half && std::abs(dot(p-on.origin,on.z))<reach && std::abs(dot(p-on.origin,on.x))<reach;
}

// The winding vanishes at both ends, where the track joins level pavement.
ParkTrack loopTrack(V2 at,float yaw,float radius,float shift,float half) {
    ParkTrack track=sweep(half,1.f,[&](float t) {
        const float a=Tau*t,s=std::sin(a),c=std::cos(a);
        const V3 p{radius*s,shift*(a-s)/Tau,.05f+radius*(1-c)};
        return std::pair{pose({at,0},yaw).point(p),pose({},yaw).vector({-s,0,c})};
    });
    track.walls=true;
    return finish(std::move(track));
}

ParkTrack corkscrew(V2 at,float yaw,float length,float radius,float half,float turns) {
    // The line winds around an axis at the height of its radius, slow at first and at the end.
    ParkTrack track=sweep(half,1.f,[&](float t) {
        const float a=Tau*turns*(t-std::sin(Tau*t)/Tau);
        // The axis climbs until the corners of the ribbon clear the ground.
        const float lift=(std::hypot(radius,half)-radius)*smooth(0,.28f,std::min(t,1-t));
        const V3 p{length*t,radius*std::sin(a),.05f+radius*(1-std::cos(a))+lift};
        return std::pair{pose({at,0},yaw).point(p),pose({},yaw).vector({0,-std::sin(a),std::cos(a)})};
    });
    track.walls=true;
    return finish(std::move(track));
}

ParkTrack pipe(std::span<const V3> path,float radius,float flare) {
    const int n=int(path.size())-1;
    const auto knot=[&](int i) {return path[std::clamp(i,0,n)];};
    ParkTrack track=sweep(Pi*radius,1.f,[&](float t) {
        const float x=t*n;
        const int i=std::min(int(x),n-1);
        const float u=x-i;
        const V3 a=knot(i),b=knot(i+1);
        const V3 in=i>0 ? (b-knot(i-1))*.5f : b-a,out=i+1<n ? (knot(i+2)-a)*.5f : b-a;
        const V3 p=a*((1+2*u)*(1-u)*(1-u))+b*(u*u*(3-2*u))+in*(u*(1-u)*(1-u))-out*(u*u*(1-u));
        return std::pair{p+Up*.05f,Up};
    });
    for (std::size_t i=0;i<track.line.size();++i) {
        const float s=track.step*float(i);
        track.curl.push_back(smooth(0,flare,std::min(s,track.length()-s))/radius);
    }
    track.thickness=.16f;
    track.skin=Skin::Steel;
    return finish(std::move(track));
}

ParkTrack wave(V2 at,float yaw,float length,float radius,float turn) {
    constexpr float apron=.61f,crest=3.3f; // Widths in radii, on either side of the foot.
    ParkTrack track;
    track.half=.5f*(apron+crest)*radius;
    track.foot=apron*radius-track.half;
    track.thickness=.35f;
    track.step=length/std::round(length);
    for (int i=0;i<=int(std::round(length));++i) {
        // It opens toward both ends, so the way in is wide. It bends away from its wall, so speed alone carries a car up.
        const float s=track.step*float(i);
        const V2 way=dir(yaw+turn*(.5f-smooth(0,length,s)));
        track.line.push_back({{at,.05f},{way,0},{right(way),0},Up});
        at=at+way*track.step;
        track.curl.push_back(smooth(0,40,std::min(s,length-s))/radius);
    }
    track.skin=Skin::Painted;
    track.label="THE WAVE";
    return finish(std::move(track));
}

ParkTrack spiral(V2 middle,float yaw,float radius,float turns,float run,float height,float half,float bank) {
    constexpr float out=18;
    const float round=Tau*turns*radius,length=run+round+out,grade=(height-half*std::sin(bank))/(length-.5f*(run+out));
    ParkTrack track=sweep(half,1.f,[&](float t) {
        const float s=t*length,a=clamp(s-run,0.f,round)/radius; // Turned so far.
        const V2 way=dir(yaw+a),in=right(way);
        const V2 p=middle-in*radius+way*(std::min(0.f,s-run)+std::max(0.f,s-run-round));
        const float lean=bank*smooth(run-26,run+26,s)*(1-smooth(length-46,length-8,s)),tail=std::max(0.f,s-length+out);
        const float climb=s<run ? .5f*grade*s*s/run : grade*(s-.5f*run);
        // The inner edge stays above the ground. The last metres are level.
        const float z=.05f+climb+half*std::sin(bank)*smooth(run-26,run+26,s)-.5f*grade*tail*tail/out;
        return std::pair{V3{p,z},V3{in*std::sin(lean),std::cos(lean)}};
    });
    track.walls=true;
    track.label="KILN";
    return finish(std::move(track));
}

ParkTrack wallRide(std::span<const V2> path,float half,float bank,float ease) {
    std::vector<V3> line;
    for (V2 p:path) line.push_back({p,0});
    const float full=std::abs(bank);
    ParkTrack flat=pipe(line,1,1); // Only its evenly spaced middle is used.
    ParkTrack track;
    track.half=half;
    track.step=flat.step;
    const float length=flat.length();
    for (std::size_t i=0;i<flat.line.size();++i) {
        const float s=flat.step*float(i),a=std::copysign(full*smooth(0,ease,std::min(s,length-s)),bank);
        Frame f=flat.line[i];
        // The lower edge stays on the ground.
        const V3 side=f.y*std::cos(a)-f.z*std::sin(a);
        const float hinge=bank>0 ? half : -half;
        f.origin+=f.y*hinge-side*hinge;
        f.y=side;
        f.z=cross(f.x,side);
        track.line.push_back(f);
    }
    for (std::size_t i=0;i<track.line.size();++i) {
        auto& f=track.line[i];
        const auto& a=track.line[i ? i-1 : 0].origin;
        const auto& b=track.line[std::min(i+1,track.line.size()-1)].origin;
        f.x=unit(b-a);
        f.y=unit(f.y-f.x*dot(f.x,f.y));
        f.z=cross(f.x,f.y);
    }
    return finish(std::move(track));
}

Profile deckRamp() {return climb(StuntPark::Deck,.34f,22);}

void parkRim(ParkLayout& to,const StuntPark& park) {
    const Profile face=curveUp(park.foot,std::tan(RimAngle));
    const float corner=StuntPark::Corner;
    const V2 straight=park.half-V2{corner,corner};
    const auto wall=[&](V2 from,V2 along,float length,bool deck=false) { // It climbs outward, to the right of the way along.
        ParkPiece piece;
        piece.rim=true;
        piece.width=length;
        piece.yaw=heading(right(along));
        piece.at=from+along*(.5f*length)-right(along)*park.foot;
        piece.line=face;
        if (deck) { // Over the street and up to it on both sides.
            const Profile up=deckRamp();
            const float out=.5f*length-park.avenueHalf-up.back().d;
            piece.floor=Profile{{0,0},{out,0}}+up+Profile{{0,0},{2*park.avenueHalf,0}}+reversed(up);
        }
        to.add(piece);
    };
    const float gate=park.entrance.y-park.center.y,open=StuntPark::EntranceHalfWidth;
    for (float side:{-1.f,1.f}) wall({-side*straight.x,side*park.half.y},{side,0},2*straight.x,park.avenueHalf>0);
    wall({-park.half.x,-straight.y},{0,1},2*straight.y);
    wall({park.half.x,gate-open},{0,-1},gate-open+straight.y);
    wall({park.half.x,straight.y},{0,-1},straight.y-gate-open);
    for (float x:{-1.f,1.f}) for (float y:{-1.f,1.f}) {
        ParkPiece turn;
        turn.rim=true;
        turn.shape=ParkPiece::Shape::Ring;
        turn.at={x*straight.x,y*straight.y};
        turn.yaw=heading({x,y});
        turn.sweep=.25f*Pi;
        turn.lobes={{{},{},corner-park.foot,0}};
        turn.line=face;
        to.add(turn);
    }
}

// Low exposed edges stop bumpers. The curved face and underside are swept in three dimensions in NSFlight.
static void trackFaces(const ParkTrack& track,std::vector<ParkFace>& to) {
    constexpr float clear=2.4f;
    const int count=std::max(2,int(track.length()/2));
    for (int i=0;i<count;++i) for (float sign:{-1.f,1.f}) {
        const float s=track.length()*(i+.5f)/count;
        // Leave a bumper's room at the tapered entrances. Away from them the raised
        // curb can stand out over the ground even when the ribbon itself is flush.
        const bool curb=track.walls && std::min(s,track.length()-s)>=ParkTrack::CurbRun+track.length()/count;
        const auto edge=[&](float at) {
            const Frame f=track.at(at,sign*track.half);
            return curb ? f.origin+f.z*ParkTrack::CurbHeight : f.origin;
        };
        const V3 a=edge(track.length()*i/count),b=edge(track.length()*(i+1)/count);
        const float z=.5f*(a.z+b.z),high=edge(s).z;
        if (z>clear || std::max(z,high)<.3f || len2((b-a).xy())<.01f) continue;
        const V2 out=track.middle(s).y.xy()*sign;
        V2 normal=right(unit((b-a).xy()));
        if (dot(normal,out)<0) normal=-normal;
        to.push_back({a.xy(),b.xy(),std::max(0.f,z-.8f),std::max(z,high),normal});
    }
    // Only the raised, walled tracks need a stop across their backs. Open banks meet the floor along an edge.
    if (!track.walls) return;
    for (bool far:{false,true}) for (float x=0;x<.5f*track.length();x+=.5f) {
        const Frame f=track.middle(far ? track.length()-x : x);
        if (f.origin.z<1.2f) continue;
        if (len(f.z.xy())>.05f)
            to.push_back({(f.origin-f.y*track.half).xy(),(f.origin+f.y*track.half).xy(),0,f.origin.z,-unit(f.z.xy())});
        break;
    }
}

const ParkLayout& parkLayout(const StuntPark& park) {
    static const auto layouts=[] {
        std::array<ParkLayout,StuntParks.size()> all;
        for (std::size_t n=0;n<all.size();++n) {
            ParkLayout& to=all[n];
            const StuntPark& where=StuntParks[n];
            if (n) kilnLayout(to,where);
            else breakwaterLayout(to,where);
            for (int id=0;id<int(to.pieces.size());++id) {
                const ParkPiece& piece=to.pieces[id];
                const auto face=[&](V2 a,V2 b,float low,float high,int owner=-1) { // Solid to the right of the way from a to b.
                    // A ramp can cover the middle of a step and leave a narrow upright face at either end.
                    const float span=a.x==b.x && piece.bore==0 ? .5f : 4.f;
                    const int parts=std::max(1,int(std::ceil(len(b-a)/span)));
                    if (high-low>.2f) for (int i=0;i<parts;++i) {
                        const V2 u=lerp(a,b,float(i)/parts),v=lerp(a,b,float(i+1)/parts);
                        float top=high;
                        if (a.x==b.x && piece.bore==0 && !piece.across.empty())
                            top=std::min(top,piece.base+profileHeight(piece.across,.5f*(piece.width-std::abs(u.y+v.y))));
                        if (top-low>.2f) to.faces.push_back({piece.world(u),piece.world(v),low,top,-rotate(right(unit(b-a)),piece.yaw),owner});
                    }
                };
                const Profile& line=piece.line;
                if (piece.shape==ParkPiece::Shape::Run) {
                    const float y=.5f*piece.width;
                    // Each step in the profile, and both of its ends.
                    const auto step=[&](float d,float before,float behind,bool end=false) {
                        if (end && piece.bore>0) { // The mouth of a pipe is open down to its rounded floor.
                            const float sign=behind>before ? 1.f : -1.f,top=std::max(before,behind);
                            // End the tall walls at the actual opening and fill its curved sill up to the same edge.
                            const auto strip=[&](float u,float v,float high) {
                                face({d,sign*v},{d,sign*u},0,high,id);
                                face({d,-sign*u},{d,-sign*v},0,high,id);
                            };
                            for (int i=0;i<12;++i) {
                                const float u=y*(i/12.f),v=y*((i+1)/12.f);
                                if (v>piece.bore) strip(std::max(u,piece.bore),v,std::min(top,profileHeight(piece.across,y-.5f*(u+v))));
                            }
                            for (float u=0;u<piece.bore;u+=1.f) {
                                const float v=std::min(u+1.f,piece.bore),off=.5f*(u+v);
                                strip(u,v,piece.base+piece.bore-std::sqrt(piece.bore*piece.bore-off*off));
                            }
                            return;
                        }
                        if (piece.twist!=0) {
                            const int parts=std::max(1,int(std::ceil(piece.width)));
                            for (int i=0;i<parts;++i) {
                                const float u=lerp(-y,y,float(i)/parts),v=lerp(-y,y,float(i+1)/parts),tilt=std::min(piece.tilt(u),piece.tilt(v));
                                if (behind>before) face({d,v},{d,u},piece.base+std::max(before,-piece.base),piece.base+behind*tilt);
                                else face({d,u},{d,v},piece.base+std::max(behind,-piece.base),piece.base+before*tilt);
                            }
                            return;
                        }
                        if (behind>before) face({d,y},{d,-y},piece.base+before,piece.base+behind);
                        else face({d,-y},{d,y},piece.base+behind,piece.base+before);
                    };
                    if (!piece.rim) { // The cage goes on behind that.
                        step(line.front().d,-piece.base,line.front().z,true);
                        for (std::size_t i=1;i<line.size();++i) if (line[i].d==line[i-1].d) step(line[i].d,line[i-1].z,line[i].z);
                        step(line.back().d,line.back().z,-piece.base,true);
                    }
                    if (!piece.across.empty() && piece.across.front().z<=0) continue;
                    const int count=std::max(1,int(std::ceil((line.back().d-line.front().d)/2.f)));
                    for (int i=0;i<count;++i) {
                        const float a=lerp(line.front().d,line.back().d,float(i)/count),b=lerp(line.front().d,line.back().d,float(i+1)/count);
                        const float middle=.5f*(a+b);
                        float top=piece.base+std::min(profileHeight(line,middle-.4f),profileHeight(line,middle+.4f));
                        if (!piece.across.empty()) top=std::min(top,piece.base+piece.across.front().z);
                        face({b,y},{a,y},0,piece.base+(top-piece.base)*piece.tilt(y));
                        face({a,-y},{b,-y},0,piece.base+(top-piece.base)*piece.tilt(-y));
                    }
                } else if (line.back().z+piece.base>.2f && piece.sweep==Pi && piece.lobes.size()==1) {
                    // A drum or a round block.
                    const auto& lobe=piece.lobes[0];
                    const float r=(len2(lobe.core)>0 ? 0 : lobe.corner)+line.back().d;
                    constexpr int sides=24;
                    if (r>0 && len2(lobe.core)==0) for (int i=0;i<sides;++i)
                        face(lobe.at+dir(Tau*i/sides)*r,lobe.at+dir(Tau*(i+1)/sides)*r,0,piece.base+line.back().z);
                }
            }
            for (const ParkTrack& track:to.tracks) trackFaces(track,to.faces);
            const V2 size=indexSize(where);
            to.index.resize(std::size_t(size.x*size.y));
            for (int y=0;y<int(size.y);++y) for (int x=0;x<int(size.x);++x) {
                const V2 middle=V2{x+.5f,y+.5f}*IndexCell-where.half;
                for (int id=0;id<int(to.pieces.size());++id) {
                    const auto& piece=to.pieces[id];
                    const float room=IndexCell*.71f;
                    if (len(middle-piece.at)>piece.reach()+room) continue;
                    const V2 q=piece.local(middle);
                    if (piece.shape==ParkPiece::Shape::Run ? q.x<piece.line.front().d-room || q.x>piece.line.back().d+room || std::abs(q.y)>.5f*piece.width+room
                                                           : piece.outline(q)>piece.line.back().d+room) continue;
                    // The flat middle of a bowl is the floor itself.
                    if (piece.shape==ParkPiece::Shape::Ring && piece.base+piece.line.front().z<=0 && piece.outline(q)<piece.line.front().d-room) continue;
                    to.index[std::size_t(y*int(size.x)+x)].push_back(id);
                }
            }
            // Only what stands out over its neighbors stops a car.
            std::erase_if(to.faces,[&](ParkFace& f) {
                const V2 middle=(f.a+f.b)*.5f+f.normal*.12f;
                f.low=std::max({f.low,surface(to,where,middle,nullptr)-.05f,surface(to,where,middle+f.normal*.6f,nullptr)-.05f});
                return f.high-f.low<.25f || where.edge(middle)<0;
            });
        }
        return all;
    }();
    return layouts[std::size_t(&park-StuntParks.data())];
}

float StuntPark::rise(V2 p,V2* slope,float z) const {
    // A car up on the rim can cross the edge by a wheel before the net pushes it back. The rim still carries it there.
    V2 back;
    if (z>1 && z<1e5f) if (const float in=edge(p,&back);in<.1f) p+=back*(.1f-in);
    return surface(parkLayout(*this),*this,p,slope,z);
}

namespace {
float surface(const ParkLayout& layout,const StuntPark& park,V2 p,V2* slope,float below) {
    if (slope) *slope={};
    float top=park.bridges(p) ? StuntPark::Deck : .05f;
    const V2 size=indexSize(park);
    const int x=int((p.x+park.half.x)/IndexCell),y=int((p.y+park.half.y)/IndexCell);
    if (p.x<-park.half.x || p.y<-park.half.y || x>=int(size.x) || y>=int(size.y)) return top;
    for (int id:layout.index[std::size_t(y*int(size.x)+x)]) {
        float z;
        V2 fall;
        const ParkPiece& piece=layout.pieces[std::size_t(id)];
        if (!piece.height(p,z,slope ? &fall : nullptr)) continue;
        if (const float side=piece.local(p).y;piece.bore>0 && std::abs(side)<piece.bore+1.5f && below<piece.base+2*piece.bore-.5f) {
            const float half=.86f*piece.bore;
            const float off=clamp(side,-half,half),drop=std::sqrt(piece.bore*piece.bore-off*off);
            z=piece.base+piece.bore-drop;
            fall=rotate(V2{0,off/drop},piece.yaw);
        }
        if (z+.05f<=top) continue;
        top=z+.05f;
        if (slope) *slope=fall;
    }
    return top;
}
} // namespace

float StuntPark::edge(V2 p,V2* inward) const {
    const V2 d{std::abs(p.x)-half.x+Corner,std::abs(p.y)-half.y+Corner};
    const auto back=[&](V2 out) {if (inward) *inward={p.x<0 ? out.x : -out.x,p.y<0 ? out.y : -out.y};};
    if (d.x>0 && d.y>0) {
        back(unit(d));
        return Corner-len(d);
    }
    back(d.x>d.y ? V2{1,0} : V2{0,1});
    return Corner-std::max(d.x,d.y);
}

float StuntPark::sill(V2 p,float* grade) const {
    if (grade) *grade=0;
    if (avenueHalf<=0) return .05f;
    static const Profile up=deckRamp();
    const float z=profileHeight(up,up.back().d+avenueHalf-std::abs(p.x),grade);
    if (grade && p.x>0) *grade=-*grade;
    return z+.05f;
}

float StuntPark::net(V3 p,V3& inward) const {
    V2 back;
    const float in=edge(p.xy(),&back);
    if (gate(p)) {
        inward={};
        return 1e6f;
    }
    if (p.z<NetWall) {
        float grade;
        const V2 off{std::max(0.f,foot-in),sill(p.xy(),&grade)+foot-p.z}; // From the middle of the bend, outward and down.
        if (off.y>0 && (in<foot || foot-off.y<in)) { // Farther in that is the floor itself.
            const V2 out=unit(off);
            const V3 way{back*out.x-V2{grade*out.y,0},out.y};
            const float steep=len(way);
            inward=way/steep;
            return (foot-len(off))/steep;
        }
    }
    if (p.z<=NetWall) {
        inward={back,0};
        return in;
    }
    if (in>=NetVault) {
        inward={0,0,-1};
        return NetWall+NetVault-p.z;
    }
    const V2 off{NetVault-in,p.z-NetWall}; // From the middle of the vault, outward and up.
    const V2 out=unit(off);
    inward={back*out.x,-out.y};
    return NetVault-len(off);
}

Frame StuntPark::shell(V3 p,V3 along) const {
    V3 up;
    for (int i=0;i<3;++i) {
        const float in=net(p,up);
        if (in>1e5f) break;
        p-=up*in;
    }
    const V3 x=unit(along-up*dot(along,up));
    return {p,x,cross(up,x),up};
}

Spawn StuntPark::start(const City& city) const {
    const V3 p{center.x+half.x-7,entrance.y,Shelf+.05f};
    return {p,Pi,city.sample(p,road).road};
}

} // namespace night
