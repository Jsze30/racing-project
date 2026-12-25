#pragma once
#include "NSWorld.h"
#include <initializer_list>
#include <span>

// Drafting tools shared by the city's road plan and the Skyport's. Their notes stand beside the definitions in NSRoads.cpp.
namespace night {
std::vector<V3> fillets(std::initializer_list<V2> points,float radius,float z=6);
std::vector<V3>::iterator tangentVertex(std::vector<V3>& path,V3 p);
double horizontalLength(std::span<const V3> path);
float gradeFraction(float s,float run,float ease);
std::vector<V3> rampFork(V3 fork,V2 along,float shift,int steps);

int roadNode(City& city,V3 point);
Road& addRoad(City& city,std::string_view name,Street kind,Deck deck,std::vector<V3> path);
Road& street(City& city,V2 a,V2 b,std::string_view name,Street kind=Street::Local);
Junction& splitStreet(City& city,V3 p,bool keepStart=false);
void greenWave(Junction& node,float distance);
void expressApproach(City& city,std::string_view name,V2 a,V2 b);
void diamond(City& city,std::string_view id,V2 center,V2 axis,
             float (*elevation)(float)=[](float s) {return 16-10*smooth(75,350,s);});

template<class Profile>
void liftPath(std::vector<V3>& path,Profile rise) {
    double s=0;
    for (std::size_t i=1;i<path.size();++i) {
        s+=len(path[i].xy()-path[i-1].xy());
        path[i].z+=rise(float(s));
    }
}
} // namespace night
