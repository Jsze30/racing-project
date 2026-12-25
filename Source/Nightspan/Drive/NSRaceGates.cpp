#include "NSGame.h"

namespace night {
namespace {

constexpr Mat graphite{0x101923,.52f,.14f};
constexpr Mat yellow=lit(0xffc315,1.15f);
constexpr Mat pearl=lit(0xfff9e7,.86f);
constexpr Mat enamel{0xffc51b,.54f,0,.57f,Surface::Marking};
constexpr float inkLift=.026f;

// Both the pavement and the two faces of a flag use adjoining tiles, with
// no second sheet of ink competing for depth at a shallow viewing angle.
void checks(Geo g,V3 origin,V3 a,V3 b,int rows,int columns,Mat light) {
    for (int i=0;i<rows;++i) {
        for (int j=0;j<columns;++j) {
            const V3 p=origin+a*float(i)+b*float(j);
            g.quad(p,p+a,p+a+b,p+b,(i+j)%2 ? graphite : light);
        }
    }
}

void chevron(Geo g,V3 tip,V3 run,V3 wing,Mat color) {
    const V3 back=tip-run,stroke=run*.54f;
    g.quad(back-wing-stroke,back-wing,tip,tip-stroke,color);
    g.quad(tip-stroke,tip,back+wing,back+wing-stroke,color);
}

void flag(Geo post,float side,Mat light) {
    const float y=-side*.48f;
    post.box({0,y,3.49f},{.11f,1.24f,.94f},graphite);
    post.box({0,y,4.f},{.13f,1.24f,.08f},yellow);
    for (float face:{-1.f,1.f})
        checks(post,{-.059f*face,y-face*.55f,3.16f},Up*.22f,{0,face*.22f,0},3,5,light);
}

// Anchor each foot separately. The crown slopes in opposite directions
// either side of the centre, even on roads with no bank at the centreline.
Geo roadside(Geo g,const Road& road,float s,float offset,float travel) {
    const V3 foot=road.surface(s,offset);
    const V3 along=road.tangent(s)*travel;
    const V3 across=(foot-road.at(s))*(travel/offset);
    const V3 normal=unit(cross(along,across));
    return g.local({foot,along,cross(normal,along),normal});
}

// A temporary sign has no collision fixture to shorten the chase boom.
// Hide only the board beside the lens, leaving its road paint in place.
bool besideLens(const Geo& sign,V3 eye,float width) {
    const V3 d=eye-sign.frame.origin;
    return std::abs(dot(d,sign.frame.x))<1.65f && std::abs(dot(d,sign.frame.y))<width+.35f &&
           std::abs(dot(d,sign.frame.z)-2.f)<2.5f;
}

void entryPad(Geo g,const City& city,const Spawn& pad,V3 eye) {
    if (pad.road<0 || len2(pad.p-eye)>185.f*185.f) return;
    const Hit hit=city.sample(pad.p,pad.road);
    if (hit.road!=pad.road) return;
    const Road& road=city.roads[hit.road];
    for (float side:{-1.f,1.f}) {
        Geo post=roadside(g,road,hit.s,side*(road.halfWidth-.14f),1);
        if (!besideLens(post,eye,1.1f)) {
            post.box({0,0,1.55f},{.12f,.16f,3.16f},graphite);
            post.box({0,0,2.03f},{.14f,.17f,1.93f},yellow);
            flag(post,side,yellow);
        }

        // Mark both approach lanes. A GPS route can reach the opposite lane.
        if (len2(eye-hit.p)>105.f*105.f) continue;
        const float lane=side*std::abs(hit.offset);
        auto point=[&](float x,float y) {
            return road.surface(hit.s+x,lane+y)+Up*inkLift;
        };
        for (float end:{-1.f,1.f}) {
            auto p=[&](float x,float y){return point(end*x,end*y);};
            g.quad(p(1.2f,-1.2f),p(3.25f,-1.2f),p(3.25f,-.97f),p(1.2f,-.97f),enamel);
            g.quad(p(1.2f,.97f),p(3.25f,.97f),p(3.25f,1.2f),p(1.2f,1.2f),enamel);
            g.quad(p(3.25f,-1.2f),p(3.85f,-.82f),p(3.85f,.82f),p(3.25f,1.2f),enamel);
            g.quad(p(4.09f,-.8f),p(4.28f,-.68f),p(4.28f,.68f),p(4.09f,.8f),enamel);
        }
        const V3 first=point(-1.2f,-1.2f);
        checks(g,first,(point(1.2f,-1.2f)-first)/3,(point(-1.2f,1.2f)-first)/4,3,4,enamel);
    }
}

void gatePost(Geo post,float side,Mat lens,bool stripe,bool finish) {
    const float top=stripe ? 3.02f : 2.42f;
    post.box({0,0,top*.5f-.03f},{.19f,.27f,top+.06f},graphite);
    post.box({0,0,top*.5f},{.21f,.19f,top-.3f},lens);
    if (stripe) {
        flag(post,side,finish ? pearl : yellow);
        return;
    }
    const float y=-side*.29f;
    post.box({0,y,3.04f},{.19f,.9f,1.24f},graphite);
    post.box({0,y,3.71f},{.2f,.9f,.1f},lens);
    for (float z:{3.05f,3.5f})
        chevron(post,{-.101f,y,z},Up*.28f,{0,.36f,0},lens);
}

void gate(Geo g,const City& city,const Hit& mark,V3 eye,bool stripe,bool finish,bool primary) {
    const float distance2=len2(mark.p-eye);
    if (distance2>310.f*310.f) return;
    // Course metres can run backwards along a road or begin mid-span.
    const Hit hit=city.sample(mark.p,mark.road);
    if (!hit.valid()) return;
    const Road& road=city.roads[hit.road];
    const float travel=dot(mark.tangent,hit.tangent)<0 ? -1.f : 1.f;
    const float edge=std::min(mark.halfWidth,road.halfWidth)-.18f;
    if (edge<1) return;
    const Mat lens=primary ? yellow : lit(0xffb829,.48f);
    for (float side:{-1.f,1.f}) {
        const float offset=side*travel*edge;
        Geo post=roadside(g,road,hit.s,offset,travel);
        if (!besideLens(post,eye,stripe ? 1.1f : .74f)) gatePost(post,side,lens,stripe,finish);
        if (distance2>130.f*130.f) continue;

        auto point=[&](float x,float fraction) {
            return road.surface(hit.s+x,offset*fraction)+Up*inkLift;
        };
        const float start=offset<0 ? 1.f : 0.f;
        const float end=1-start;
        if (stripe) {
            // Even columns keep the checks alternating across the crown.
            const int columns=2*int(std::round(edge/1.08f));
            const V3 p=point(-.56f,start);
            checks(g,p,(point(.56f,start)-p)*.5f,(point(-.56f,end)-p)/float(columns),
                   2,columns,finish ? pearl : enamel);
            for (float x:{-.85f,.68f})
                g.quad(point(x,start),point(x+.17f,start),point(x+.17f,end),point(x,end),enamel);
        } else {
            g.quad(point(-.13f,start),point(.13f,start),point(.13f,end),point(-.13f,end),enamel);
            const float width=std::min(1.14f,edge*.32f);
            const V3 wing=(point(0,1)-point(0,0))*(side*width/edge);
            const V3 tip=point(-travel*.87f,.5f);
            chevron(g,tip,tip-point(-travel*2.12f,.5f),wing,enamel);
        }
    }
}

void gate(Geo g,const City& city,const Course& course,int number,V3 eye,bool primary) {
    // Gate zero is the grid. Each full group ends at the lap stripe.
    const int count=int(course.checkpoints.size());
    const float metres=number==0 ? 0.f : course.checkpoints[(number-1)%count];
    gate(g,city,course.at(metres),eye,number%count==0,number==course.laps*count,primary);
}

// Face the incoming pack from the outside of the turn. Keep the centre of
// the road and the view over the cars open, including at elevated forks.
void turnBoard(Geo g,const City& city,const Course& course,const Course::Turn& turn,V3 eye) {
    const float direction=turn.angle>0 ? 1.f : -1.f;
    const Hit in=course.at(std::max(0.f,turn.s-24));
    const Hit out=course.at(std::min(course.length(),turn.s+in.halfWidth+3));
    if (len2(out.p-eye)>240.f*240.f) return;
    const Hit hit=city.sample(out.p,out.road);
    if (!hit.valid()) return;
    const Road& road=city.roads[hit.road];
    const float travel=dot(out.tangent,hit.tangent)<0 ? -1.f : 1.f;
    const V3 foot=road.surface(hit.s,-direction*travel*(road.halfWidth-.14f));
    Geo sign=g.local(foot,heading(in.tangent.xy()));
    if (besideLens(sign,eye,1.68f)) return;
    sign.box({0,0,1.25f},{.13f,.13f,2.56f},graphite);
    sign.box({0,0,3.04f},{.14f,3.36f,1.32f},graphite);
    for (float y:{-1.f,0.f,1.f})
        chevron(sign,{-.078f,y+direction*.43f,3.04f},{0,direction*.54f,0},-Up*(direction*.55f),yellow);
}

} // namespace

void raceGeometry(Mesh& out,const Game& game,V3 eye) {
    if (!game.city) return;
    const City& city=*game.city;
    const Race& race=game.race;
    Geo g{out};
    if (!race.active) {
        for (const Course& course:city.courses) entryPad(g,city,course.pad,eye);
        return;
    }
    if (race.tag()) {
        Hit mark=city.sample(race.line.p,race.line.road);
        if (dot(mark.tangent.xy(),dir(race.line.yaw))<0) mark.tangent=-mark.tangent;
        gate(g,city,mark,eye,true,false,true);
        return;
    }
    if (race.course<0 || race.course>=int(city.courses.size())) return;
    const Course& course=city.courses[race.course];
    const Race::Progress& player=race.player;
    const int count=int(course.checkpoints.size());
    if (!count || course.length()<=0) return;

    const int last=course.laps*count;
    if (race.finished()) {
        gate(g,city,course,last,eye,true);
        return;
    }
    const int lap=int(player.splits.size());
    const float progress=player.distance-float(lap)*course.length();
    const int next=std::clamp(player.next,0,count);
    const int passed=lap*count+next;
    // Keep the last gate until the chase camera, too, has crossed the line.
    const float previous=next==0 ? 0.f : course.checkpoints[next-1];
    if (progress-previous<14.f)
        gate(g,city,course,passed,eye,true);
    for (int i=1;i<=3 && passed+i<=last;++i)
        gate(g,city,course,passed+i,eye,i==1);

    for (int ahead=0;ahead<=1 && lap+ahead<course.laps;++ahead) {
        for (const auto& turn:course.turns) {
            const float distance=turn.s+float(ahead)*course.length()-progress;
            if (distance< -8 || distance>260 || turn.angle==0) continue;
            turnBoard(g,city,course,turn,eye);
            return;
        }
    }
}

} // namespace night
