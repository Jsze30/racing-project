#include "NSBoat.h"

namespace night {

using enum Craftwork;

// Real boats keep their real proportions. Speeds are a little above life, so that a boat feels fast next to a car.
// Name, class, ride, drive, made up | bow, stern, half beam, height, draft, mass | top, thrust, launch, stop | turn, helm loss, grip, lean, plane | screw | eye
const std::array<Hull,BoatCount> Hulls{{
    {"Sea-Doo RXP-X",Sport,Ride::Plane,Drive::Jet,false,1.75f,1.57f,.62f,1.15f,.28f,440,37,10.5f,11.8f,3.9f,1.95f,.05f,2.4f,30,6,{-1.5f,0,-.12f},{.04f,0,1.20f}},
    {"Midge",Sport,Ride::Foil,Drive::Screw,true,1.55f,1.25f,.46f,1.25f,.85f,210,30,8.5f,9.5f,3.5f,2.05f,.07f,4.2f,34,7,{-.55f,0,-.75f},{-.04f,0,1.39f}},
    {"Zodiac Milpro 470",Sport,Ride::Plane,Drive::Outboard,false,2.45f,2.25f,1.02f,1.35f,.45f,640,25,5.4f,5.7f,3.1f,1.65f,.12f,2.0f,10,6.5f,{-2.21f,0,-.24f},{-.47f,.20f,1.40f}},
    {"MasterCraft X24",Sport,Ride::Plane,Drive::Screw,false,3.75f,3.55f,1.30f,2.65f,.70f,2700,24,5.6f,3.05f,3.3f,1.35f,.15f,2.6f,13,7.5f,{-2.6f,0,-.55f},{.15f,.52f,1.55f}},
    {"Boston Whaler 420",Sport,Ride::Plane,Drive::Outboard,false,6.6f,6.5f,1.98f,3.6f,.85f,10800,31,4.6f,1.85f,2.8f,1.05f,.2f,2.5f,11,9.5f,{-6.35f,.82f,-.46f},{-.45f,.30f,2.24f}},
    {"Cigarette 515",Race,Ride::Plane,Drive::Screw,false,8.2f,7.5f,1.47f,2.05f,.80f,8200,63,9.6f,7.4f,5,.92f,.16f,2.2f,13,13,{-7.35f,.62f,-.55f},{-3.0f,.42f,1.67f}},
    {"Mystic C5000",Race,Ride::Plane,Drive::Screw,false,7.9f,7.35f,1.78f,1.95f,.70f,5600,80,12.2f,6.9f,5.5f,.82f,.18f,2.7f,6,16,{-7.2f,1.12f,-.45f},{-2.6f,.52f,1.56f}},
    {"Unlimited Hydroplane",Race,Ride::Plane,Drive::Screw,false,5.3f,4.0f,2.15f,2.75f,.45f,3100,92,15,8.6f,6.1f,.95f,.14f,1.7f,4,18,{-3.75f,0,-.30f},{.45f,0,1.21f}},
    {"Selkie",Race,Ride::Foil,Drive::Screw,true,4.6f,4.2f,1.55f,1.65f,1.55f,1350,58,11.2f,10.4f,4.4f,1.25f,.13f,4.6f,26,11,{-2.9f,0,-1.35f},{-.62f,0,1.21f}},
    {"Riva Aquarama",Yacht,Ride::Plane,Drive::Screw,false,4.55f,4.25f,1.31f,1.55f,.72f,3000,27,5.9f,5.3f,3.3f,1.20f,.15f,2.1f,15,8,{-3.2f,.48f,-.50f},{.30f,.45f,1.34f}},
    {"Wally 118",Yacht,Ride::Plane,Drive::Jet,false,18.6f,17.4f,4.10f,5.4f,1.30f,95000,40,4.5f,2.6f,3.1f,.46f,.25f,2.3f,7,15,{-17.f,1.6f,-.60f},{.80f,0,4.25f}},
    {"Sable Star",Yacht,Ride::Displace,Drive::Screw,true,33.f,31.f,5.75f,17.5f,3.20f,920000,19,1.65f,1.22f,1.05f,.21f,.25f,2.6f,-3,0,{-28.5f,2.6f,-2.4f},{12.5f,0,10.6f}},
    {"AC75",Yacht,Ride::Foil,Drive::Sail,false,11.6f,9.1f,2.50f,28.f,4.20f,7600,34,5.5f,3.6f,2.2f,.82f,.2f,3.8f,5,9,{-8.2f,0,-1.8f},{-5.6f,1.5f,1.90f}},
    {"Spindrift",Yacht,Ride::Displace,Drive::Sail,true,9.4f,8.7f,2.45f,26.f,3.10f,17500,14,2.35f,1.85f,1.38f,.55f,.22f,2.8f,9,0,{-7.4f,0,-1.2f},{-6.1f,.70f,2.45f}},
    {"Everglades Airboat",Work,Ride::Plane,Drive::Air,false,2.75f,2.75f,1.22f,3.30f,.22f,820,32,6.8f,6.1f,1.9f,1.85f,.13f,.5f,5,4.5f,{-2.1f,0,1.75f},{-.46f,0,2.78f}},
    {"Damen ASD 2810",Work,Ride::Displace,Drive::Screw,false,14.6f,14.2f,5.20f,15.5f,4.00f,480000,10,2.3f,2.35f,2.15f,.52f,.25f,3.4f,-5,0,{-10.5f,2.6f,-3.2f},{3.6f,0,9.10f}},
    {"Rimehook Trawler",Work,Ride::Displace,Drive::Screw,true,12.4f,11.6f,3.55f,12.5f,2.90f,185000,11,1.95f,1.6f,1.4f,.40f,.25f,2.8f,-5,0,{-10.4f,0,-2.1f},{4.4f,0,6.20f}},
    {"Cormorant",Work,Ride::Displace,Drive::Screw,true,19.f,19.f,4.60f,12.8f,2.20f,260000,14,1.85f,1.52f,1.45f,.34f,.25f,2.8f,-4,0,{-17.2f,2.f,-1.6f},{5.4f,0,6.75f}},
    {"Response Boat 45",Work,Ride::Plane,Drive::Jet,false,7.1f,6.6f,2.22f,5.9f,.95f,16500,26,5.3f,4.1f,4.7f,1.00f,.19f,2.6f,11,9,{-6.4f,.85f,-.45f},{.90f,.42f,3.30f}},
    {"Constable",Work,Ride::Plane,Drive::Outboard,true,5.9f,5.75f,1.62f,3.35f,.80f,5200,42,6.6f,4.4f,3.6f,1.25f,.17f,2.6f,15,9.5f,{-5.62f,.62f,-.48f},{.23f,.36f,1.97f}},
    {"Elco 80 PT",Work,Ride::Plane,Drive::Screw,false,12.6f,11.8f,3.15f,8.4f,1.50f,51000,27,4.2f,3.2f,2.5f,.62f,.23f,2.2f,8,12,{-10.6f,1.35f,-1.1f},{1.40f,.55f,4.60f}},
    {"Griffon 2000TD",Work,Ride::Hover,Drive::Air,false,6.2f,6.5f,3.05f,4.4f,.05f,6900,24,4.6f,3.9f,2.9f,1.30f,.18f,.45f,5,0,{-5.4f,0,2.35f},{2.6f,-.45f,2.55f}},
    {"Nocturne",Work,Ride::Plane,Drive::Jet,true,16.8f,15.8f,4.30f,7.2f,1.45f,88000,45,5.1f,3.15f,3.9f,.55f,.24f,2.5f,8,15,{-15.4f,1.9f,-.70f},{4.2f,.55f,4.60f}},
    {"Ember",Sport,Ride::Plane,Drive::Jet,true,4.9f,4.5f,1.48f,1.55f,.40f,1900,55,11.5f,8.9f,5.9f,1.55f,.14f,1.6f,21,8,{-4.42f,.85f,.32f},{-.35f,0,1.25f}},
    {"Lantern Gondola",Work,Ride::Displace,Drive::Screw,true,5.9f,5.2f,.82f,2.35f,.42f,720,16,3,2.7f,1.8f,.80f,.16f,2.0f,4,0,{-4.6f,0,-.25f},{-3.9f,.18f,2.35f}},
    {"Ion Skimmer",Sport,Ride::Hover,Drive::Ion,true,5.4f,4.4f,2.25f,1.75f,.08f,1550,66,11.8f,11.4f,6.1f,1.40f,.14f,1.1f,19,0,{-4.0f,1.44f,.86f},{.27f,0,1.19f}},
}};

} // namespace night
