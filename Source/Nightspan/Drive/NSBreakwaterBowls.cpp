#include "NSPark.h"

// Breakwater Bowls, 552 m by 224 m. A street plaza in the east, by the gate, and the bowls in the west.
// A wide deck joins them over the avenue. Everything here suits 40 to 160 km/h.
namespace night {

void breakwaterLayout(ParkLayout& to,const StuntPark& park) {
    using Lobe=ParkPiece::Lobe;
    parkRim(to,park);

    // The deck over the avenue, with a long slope up to it on both sides. Two kickers on its edge send the fast ones across.
    const Profile up=deckRamp();
    for (float side:{-1.f,1.f}) {
        const float yaw=side>0 ? Pi : 0;
        const float foot=side*(park.avenueHalf+up.back().d);
        to.add(runPiece({foot,0},yaw,2*park.half.y,up)); // To the very edge, or a wheel drops in beside it.
        // They carry the slope on over the edge, side by side, so each side lands beside the kicker of the other.
        for (float y:{-50.f,34.f}) {
            ParkPiece hop=hipped(runPiece({side*(park.avenueHalf+9),y+side*9},yaw,17,straight({{0,0},{9,9*.34f}}),Skin::Timber),.8f,3.1f);
            hop.base=profileHeight(up,up.back().d-9);
            to.add(hop);
        }
    }
    // A long ledge on the deck to climb on and to balance along.
    for (float y:{-6.f,72.f}) {
        ParkPiece crest=ledge({0,y},.5f*Pi,{26,4},.9f,.42f,Skin::Steel);
        crest.base=StuntPark::Deck;
        to.add(crest);
    }

    // East. The gate line runs straight into the loop, and its exit onto the deck.
    to.add(loopTrack({176,-6},Pi,15.5f,13,6));

    // Containers to jump onto and off, one lane each way. Their curved ends take a short jump and send a fast one on.
    for (float side:{-1.f,1.f}) {
        const float yaw=side>0 ? Pi : 0,length=side>0 ? 38.f : 18.f;
        const V2 middle=side>0 ? V2{158,-47} : V2{-98,34};
        to.add(hipped(runPiece(middle+V2{side*(.5f*length+37),0},yaw,15,lip(19,2.6f,.30f),Skin::Timber),1,2.6f));
        ParkPiece cans=runPiece({0,middle.y},yaw,12,box(length,2.6f,5,.6f),Skin::Container);
        cans.at.x=middle.x+side*.5f*cans.line.back().d;
        cans.accent=side>0 ? 0xd9542b : 0x2b7fb3;
        cans.label=side>0 ? "SEND IT" : "FULL SEND";
        to.add(cans);
    }

    // The wave. In at one end, up its wall until it hangs over you, and out at the other end.
    to.add(wave({240,-66},Pi,140,8,.3f));

    // Where the big jumps are highest: off the deck, out of the wave and onto the container.
    to.rings={{{0,-41,13},6},{{0,25,13},6},{{86,-77,7},5.5f},{{188,-47,6.6f},4}};

    // Twisted ramps that throw a car once around: to the right along the south wall, to the left beside the deck.
    to.add(barrelRamp({-180,-88},0,1,0xf0b429));
    to.add(barrelRamp({48,-56},.5f*Pi,-1,0x2ec4b6));

    // Small things between the big ones: rails, kerbs and wedges.
    const auto rail=[&](V2 middle,float yaw,float length,float height) {
        to.add(ledge(middle,yaw,{.75f*length,1.1f},.75f*height,.42f,Skin::Steel));
    };
    const auto kerb=[&](V2 middle,float yaw,V2 size,std::uint32_t color) {
        to.add(ledge(middle,yaw,size-V2{3,3},.45f,.30f,Skin::Painted,color));
    };
    rail({118,22},Pi,22,.9f);
    rail({66,-46},.5f*Pi,18,.8f);
    rail({62,82},0,20,.9f);
    rail({-236,42},0,24,.9f);
    rail({-78,90},0,30,1);
    kerb({122,-28},Pi,{16,7},0xf0b429);
    kerb({106,46},0,{16,10},0x2ec4b6);
    to.add(donut({-234,2},9,1.6f,.40f));
    kerb({100,84},0,{18,6},0x2ec4b6);
    kerb({-140,84},0,{22,7},0xf0b429);
    for (V2 at:{V2{236,-34},V2{118,84}}) to.add(ledge(at,0,{7,7},1.8f,.45f,Skin::Timber));

    // A pyramid with hips in the middle of the plaza.
    ParkPiece pyramid=runPiece({150,46},Pi,38,climb(3.6f,.38f,9)+straight({{0,0},{10,0}})+reversed(climb(3.6f,.38f,9)));
    pyramid.at.x+=.5f*pyramid.line.back().d;
    to.add(hipped(pyramid,.38f,3.6f));

    // Blocks that climb like steps, with a way off at every height.
    const std::array<float,4> steps{1.f,1.9f,2.8f,3.7f};
    to.add(runPiece({237.5f,74},Pi,10,kicker(9,1.f,.17f),Skin::Timber));
    for (int i=0;i<4;++i) {
        ParkPiece step=block({222-13.f*float(i),74},0,{13,13},steps[std::size_t(i)],Skin::Painted);
        step.accent=i%2 ? 0x2ec4b6 : 0xf0b429;
        to.add(step);
        if (i==0) continue;
        ParkPiece lift=runPiece({234.5f-13.f*float(i),74},Pi,8,straight({{0,0},{6,.9f}}),Skin::Timber);
        lift.base=steps[std::size_t(i-1)];
        to.add(lift);
    }
    ParkPiece down=runPiece({176.5f-24,74},0,13,climb(3.7f,.3f,10));
    down.at.x=176.5f-down.line.back().d;
    to.add(down);

    // A raised square with stairs on one side, a slope on the other and a long beam beside.
    to.add(ledge({88,-20},0,{20,24},2.1f,.5f,Skin::Concrete));
    to.add(runPiece({107,-20},Pi,24,straight({{0,0},{9,2.1f}}),Skin::Stairs));
    to.add(runPiece({68,-20},0,24,straight({{0,0},{10,2.1f}}),Skin::Painted));
    to.add(ledge({100,8},0,{40,2.2f},1.1f,.45f,Skin::Steel));
    // Back to back, close to the deck.
    ParkPiece ridge=runPiece({74,48},Pi,34,spine(9,.95f,1.2f));
    ridge.at.x+=.5f*ridge.line.back().d;
    to.add(ridge);
    // Bumps to hop over or to weave through.
    for (V2 at:{V2{238,18},V2{216,30},V2{236,46},V2{206,8}}) to.add(mound(at,1.3f,.32f,1.5f));

    // West. Three rooms of a bowl that run into each other.
    ParkPiece clover=bowl({-158,-26},{Lobe{{-26,-4},{},19,0},Lobe{{4,14},{},21,0},Lobe{{25,-12},{},17,0}},15,1.05f,4.5f,.45f);
    to.add(clover);
    to.add(volcano({-78,-62},4.2f,.55f,6,1.3f));
    // A round ridge to jump across, or to circle inside.
    to.add(donut({-78,2},11,1.7f,.42f));
    // A half pipe that opens at both ends, then a pipe that closes over your head.
    for (float side:{-1.f,1.f}) {
        const Profile wall=quarter(13,1.05f,3)+reversed(climb(quarter(13,1.05f,3).back().z,.6f,3));
        to.add(runPiece({-204,64+side*7.f},side*.5f*Pi,46,wall));
    }
    to.add(corkscrew({-60,64},Pi,116,8,5.5f));
}

} // namespace night
