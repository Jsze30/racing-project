#pragma once
#include "NSMath.h"
#include <array>

namespace night {
struct Geo;
void yacht(Geo g,Rng rng,int detail); // A sailing or a motor boat of 7 to 15 m, afloat at the origin with its bow at +X. Solid.
}

// Site plan of the land between the streets in the west: its lawns, its lake and the lanes that cars can take.
namespace night::westside {
// Grass in place of paving: the belt of towers along the city's edge, the south shore
// and the ground between the motorway ramps.
struct Field {V2 lo,hi;};
inline constexpr std::array<Field,6> Meadows{{
    {{-3200,-384},{-2964,2432}},{{-2964,2262},{-2368,2432}},{{-2368,2388},{-2312,2432}},{{-2312,2262},{-1548,2432}},
    {{-2816,-896},{-2436,-496}},{{-2816,-364},{-2436,128}}}};

struct Lane {
    std::array<V2,12> path;
    int count;
    float half;        // Carriageway either side of the middle.
    float verge=0;     // Room beyond it for trees, lamps and a walk.
    int fronts=0;      // Buildings on the left 1, on the right 2.
};
inline constexpr std::array<Lane,15> Lanes{{
    {{{{-848.8f,1161.8f},{-1383.4f,1954.3f}}},2,8.2f,6,3},                        // Wake Boulevard follows the run-up of the Ferry Wake jump.
    {{{{-1488,1700},{-1250,1700},{-1020,1700},{-803,1700}}},4,6.4f,5,3},         // Harbour Avenue, on the axis of Winch Road.
    {{{{-893,1104},{-866,1118},{-844,1146},{-836,1190},{-838.6f,1500},{-852,1893}}},6,5,4.6f,2}, // Behind the terminals and the marina.
    {{{{-782,1196},{-789,1500},{-802.4f,1893},{-812,2066}}},4,3.6f},             // Along the water.
    {{{{-1490,1368},{-1330,1368},{-1180,1392},{-1040,1392},{-838,1392}}},5,3.8f}, // Under the bypass.
    {{{{-1492,1544.5f},{-1436,1544.5f}}},2,3.4f},
    {{{{-1436,1544.5f},{-1120,1560},{-838,1572}}},3,3.6f,4,3},
    {{{{-1490,1895.5f},{-1436,1895.5f}}},2,3.6f},
    {{{{-1436,1895.5f},{-1180,1895.5f},{-802,1893}}},3,4.4f,4.6f,1},             // The park road.
    {{{{-1392,1368},{-1392,1895.5f}}},2,3.6f,4,3},
    {{{{-1262,1382},{-1262,1700}}},2,3.6f,4,3},
    {{{{-1010,1566},{-1010,1700},{-1000,1894}}},3,3.6f,4,3},
    // The belt road winds through the towers at the city's edge. The shore road follows the water.
    {{{{-3075,-392},{-3075,330},{-3084,480},{-3084,756},{-3056,852},{-3072,1000},{-3076,1240},{-3080,1262},{-3118,1310},{-3118,1490},{-3076,1560},{-3076,1900}}},12,4.2f,4},
    {{{{-3076,1900},{-3076,2380},{-3056,2408},{-3030,2420},{-2460,2420},{-2400,2416.5f},{-2290,2416.5f},{-2230,2420},{-1900,2420},{-1877,2400},{-1877,2335},{-1546,2321}}},12,3.6f,4},
    {{{{-1057.8f,1121},{-1052.4f,1129},{-1053.6f,1152},{-1046,1168},{-935,1290}}},5,3}, // From the street by the garage to the boulevard.
}};
inline constexpr V2 Circus{-1211.7f,1700}; // Where the avenue meets the boulevard.
inline constexpr float CircusRadius=32;

// The harbour park. Its outline turns to the right all the way around.
inline constexpr std::array<V2,9> ParkLawn{{{-1436,1905},{-808,1903},{-816,2074},{-1400,2386},{-1470,2417},{-1556,2417},{-1548,2030},{-1497,1963},{-1470,1930}}};
// The paved yard of the dock on the park's shore, in the frame of the sea wall.
inline constexpr Field DockYard{{-43,404},{-11.5f,553}};
inline constexpr V2 Lake{-1246,2076},LakeSize{60,37};
bool lawn(V2 p,float reach=0); // Grass, with no walk, run-up or water on it and no lane within reach. Buildings do not count.
} // namespace night::westside
