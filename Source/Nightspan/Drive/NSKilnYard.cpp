#include "NSPark.h"

// Kiln Jump Yard, 464 m by 820 m. Long runs from side to side with big air, all of them open both ways,
// and a tall curved edge that turns everybody round. Everything here suits 90 to 300 km/h.
namespace night {

void kilnLayout(ParkLayout& to,const StuntPark& park) {
    using Lobe=ParkPiece::Lobe;
    parkRim(to,park);

    // The gate line. The loop, then the long table.
    to.add(loopTrack({96,-28.5f},Pi,22,17,8));
    to.add(hipped(runPiece({20,-45.5f},Pi,33,table(30,6,.34f,42,.34f)),1,6));

    // Corkscrew and its way back over the waves.
    to.add(corkscrew({-104,32},0,190,10,7));
    for (int i=0;i<7;++i) to.add(hipped(runPiece({120-33*float(i),78},Pi,20,rollers(1,33,2.f),Skin::Asphalt),.6f,2));

    // The great pyramid. Straight over, or from one face to the next across its hips.
    const Profile face=climb(9,.42f,20);
    ParkPiece pyramid=runPiece({face.back().d-14,150},Pi,2*(face.back().d+8),face+straight({{0,0},{16,0}})+reversed(face));
    pyramid.across=face;
    to.add(pyramid);
    // Four tilted boxes and a round table between them. Hop from one to the next.
    for (V2 at:{V2{-112,102},V2{-72,102},V2{-112,158},V2{-72,158}}) {
        const Profile side=climb(1.9f,.6f,4);
        const V2 way=dir(.25f*Pi);
        ParkPiece crate=runPiece(at-way*(side.back().d+5),.25f*Pi,2*side.back().d+10,box(10,1.9f,4,.6f),Skin::Painted);
        crate.across=side;
        crate.accent=at.x==(at.y<130 ? -112.f : -72.f) ? 0xb23a2e : 0xf0b429;
        to.add(crate);
    }
    to.add(mound({-92,130},2.6f,.45f,6));
    // The spiral round the chimney. It ends high in the air, and a long slope below catches everybody and leads to the pyramid.
    to.add(spiral({168,124},.5f*Pi,26,1.25f,45,20,7,.85f));
    to.add(runPiece({20,150},0,34,kicker(115,14.6f,.135f)));

    // Where the big jumps are highest: the long table, the pyramid, the mega ramp, the end of the spiral, and the gaps.
    to.rings={{{-28,-45.5f,14.5f},7.5f},{{-22,150,18.5f},8.5f},{{-56,322,18},8.5f},{{126,150,21},7},{{56,-121,10},5},{{-56,-104,10},5},
              {{130,199,7.5f},4.5f},{{86,213,7.5f},4.5f}};

    // Twisted ramps that throw a car once around: to the right along the south, to the left along the west.
    to.add(barrelRamp({72,-378},Pi,1,0xf0b429));
    to.add(barrelRamp({-196,130},.5f*Pi,-1,0xb23a2e));

    // Small things between the big ones: beams, rails, kerbs, wedges and bumps.
    to.add(ledge({-84,257},0,{36,3.2f},1.6f,.45f,Skin::Steel));
    to.add(ledge({-84,276},0,{30,4},2.6f,.45f,Skin::Steel));
    const auto rail=[&](V2 middle,float yaw,float length,float height) {
        to.add(ledge(middle,yaw,{.75f*length,1.1f},.75f*height,.42f,Skin::Steel));
    };
    const auto kerb=[&](V2 middle,float yaw,V2 size,std::uint32_t color) {
        to.add(ledge(middle,yaw,size-V2{3,3},.45f,.30f,Skin::Painted,color));
    };
    for (float y:{-8.f,1.f,10.f}) rail({-6,y},0,34,y==1 ? 1.4f : .9f);
    kerb({62,-4},Pi,{24,8},0xb23a2e);
    kerb({-72,-6},Pi,{24,8},0xf0b429);
    to.add(ledge({164,-68},.25f*Pi,{8,8},2.6f,.45f,Skin::Timber));
    rail({140,-58},0,26,1);
    rail({186,-84},.5f*Pi,26,1);
    // Inside the great corners.
    for (float side:{-1.f,1.f}) {
        to.add(mound({side*112,-170},3.2f,.42f,9));
        rail({side*112,-200},0,28,1);
        kerb({side*112,-142},0,{22,8},side>0 ? 0xf0b429 : 0xb23a2e);
    }
    // A gap onto a box on the way north, one lane each way.
    for (float side:{-1.f,1.f}) to.add(hipped(runPiece({108+side*52,206-side*7},side>0 ? Pi : 0,17,lip(24,3.4f,.30f),Skin::Timber),1,3.4f));
    ParkPiece isle=runPiece({0,206},0,28,box(14,3.4f,6,.55f),Skin::Container);
    isle.at.x=108-.5f*isle.line.back().d;
    to.add(isle);
    // Bumps to weave through behind the mega ramp, and a round ridge in the south.
    for (int i=0;i<6;++i) to.add(mound({-70+44.f*float(i),i%2 ? 366.f : 354.f},1.7f,.34f,2));
    to.add(donut({-78,-326},13,2,.42f));
    // A crater to jump into and out of again, a wide box between the steps and the mega ramp, and something inside every turn.
    to.add(donut({-146,338},30,4,.5f));
    ParkPiece ridge=hipped(runPiece({0,278},0,26,box(22,3.2f,9,.42f),Skin::Painted),.5f,3.2f);
    ridge.at.x=34-.5f*ridge.line.back().d;
    to.add(ridge);
    for (float y:{266.f,286.f}) rail({178,y},0,30,1);
    to.add(ledge({-158,212},.25f*Pi,{9,9},2.6f,.45f,Skin::Timber));
    to.add(mound({-124,-7},2.4f,.42f,8));
    for (V2 at:{V2{-196,-90},V2{-196,-60},V2{-196,52}}) to.add(mound(at,1.6f,.34f,2));

    // Terraces. A step up from either side onto the high ground, over the edge or down the slope.
    const Profile bank=climb(5.6f,.85f,6);
    ParkPiece high=runPiece({46+bank.back().d,-128},Pi,66+2*bank.back().d,box(92,5.6f,6,.85f));
    high.across=bank;
    to.add(high);
    for (float side:{-1.f,1.f}) {
        const float yaw=side>0 ? Pi : 0,lane=side>0 ? -121 : -104;
        // A gap of 20 m between the lip and the edge, for the fast line. Each way has its own lane.
        to.add(hipped(runPiece({side*(46+20+30),lane},yaw,19,lip(30,6.2f,.36f),Skin::Timber),1.2f,6.2f));
        // Everywhere else the way up and down is a wide slope.
        const Profile way=climb(5.6f,.30f,18);
        const float foot=side*(46+way.back().d);
        if (side<0) to.add(runPiece({foot,-137.5f},yaw,47,way,Skin::Painted));
        else for (V2 strip:{V2{-104,15},V2{-146,30}}) to.add(runPiece({foot,strip.x},yaw,strip.y,way,Skin::Painted));
    }
    // A funbox in the middle of the high ground, with hips.
    ParkPiece hill=hipped(runPiece({0,-146},Pi,20,box(9,2.2f,6,.42f)),.42f,2.2f);
    hill.at.x=.5f*hill.line.back().d;
    hill.base=5.6f;
    hill.skin=Skin::Painted;
    to.add(hill);

    // The full pipe under its mound. Ride through it, around in it, or over the top.
    constexpr float bore=9;
    const std::array<V3,3> way{{{-104,-232,0},{0,-232,0},{104,-232,0}}};
    to.add(pipe(way,bore,26));
    ParkPiece mound=runPiece({-76,-232},0,96,{{0,2*bore+1},{152,2*bore+1}});
    mound.across=climb(2*bore+1,.62f,14);
    mound.bore=bore+.05f;
    to.add(mound);

    // Banked corners join the lines into circuits. Out of the pipe, round, over the terrace, round and into the pipe again.
    for (float side:{-1.f,1.f}) to.add(berm({side*118,-170},side>0 ? 0 : Pi,60,.56f*Pi,19,10));
    // From the long table to the corkscrew, and from there to the waves.
    to.add(berm({-126,-6.75f},Pi,37,.56f*Pi,16,8.5f));
    to.add(berm({128,55},0,21,.56f*Pi,13,7));

    // South. The volcano, a half pipe and a deep bowl.
    to.add(volcano({-140,-326},9,.6f,11,2.4f));
    for (float side:{-1.f,1.f}) {
        const Profile wall=quarter(17,1.1f,4);
        to.add(runPiece({10,-330+side*10.f},side*.5f*Pi,110,wall+reversed(climb(wall.back().z,.62f,4))));
    }
    to.add(bowl({142,-318},{Lobe{{-12,10},{},25,0},Lobe{{14,-12},{},22,0}},20,1.1f,4,.5f));

    // North. The mega ramp: up the tower, down the roll-in and over the long table. From the west it is the way up.
    // Wide crests, or a fast car would leave the tower before the slope begins.
    const auto slopeUp=[](float slope,float foot,float crest) {
        const Profile a=curveUp(foot,slope),b=curveOver(crest,slope);
        const float rest=26-a.back().z-b.back().z;
        return a+straight({{0,0},{rest/slope,rest}})+b;
    };
    const Profile mega=slopeUp(.36f,30,56)+straight({{0,0},{5,0}})+reversed(slopeUp(.55f,36,64))+straight({{0,0},{12,0}})+table(34,8,.44f,48,.40f);
    to.add(runPiece({202,322},Pi,24,mega));
    // A stepped pyramid. Climb it stage by stage, or clear a corner.
    for (int i=0;i<3;++i) {
        const Profile side=climb(1.7f,.7f,3);
        const float top=34.f-13.f*float(i);
        ParkPiece stage=runPiece({-160-.5f*top-side.back().d,276},0,top+2*side.back().d,box(top,1.7f,3,.7f),i%2 ? Skin::Painted : Skin::Concrete);
        stage.across=side;
        stage.base=1.7f*float(i);
        to.add(stage);
    }
    // Boxes in a row, each higher than the last. A lip on each throws a car onto the next.
    const std::array<float,5> rise{1.6f,2.6f,3.6f,4.6f,5.6f};
    to.add(runPiece({168,238},Pi,16,kicker(16,1.6f,.18f),Skin::Timber));
    for (int i=0;i<5;++i) {
        ParkPiece step=block({140-24.f*float(i),238},0,{24,16},rise[std::size_t(i)],i%2 ? Skin::Painted : Skin::Container);
        step.accent=i%2 ? 0xf0b429 : 0xb23a2e;
        to.add(step);
        if (i==4) continue;
        ParkPiece lip=runPiece({135-24.f*float(i),238},Pi,16,kicker(7,.95f,.22f),Skin::Timber);
        lip.base=rise[std::size_t(i)];
        to.add(lip);
    }
    ParkPiece out=runPiece({0,238},0,16,climb(5.6f,.3f,14));
    out.at.x=32-out.line.back().d;
    to.add(out);
    // A long banked wall, from the boxes round the corner and out into the yard.
    const std::array<V2,6> wall{{{-14,236},{-74,234},{-130,216},{-168,174},{-180,118},{-180,56}}};
    to.add(wallRide(wall,6,.95f,95));
}

} // namespace night
