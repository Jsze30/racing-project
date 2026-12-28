#include "NSGame.h"

namespace night {

void boatCourses(std::vector<Course>& out) {
    // Stay inside the Cormorant's circuit, between Tidemark and the feet of Saltglass Way.
    out.push_back(craftCourse("Glasswater","Ease left at the middle pair, then let the bow come round towards Helix.",1,1,0,{
        {{-385, 86,0},46,0,29},
        {{-248,126,0},46,0,34},
        {{-125,145,0},40,0,34},
        {{   0,124,0},36,0,33},
        {{ 122, 79,0},33,0,34},
        {{ 246, 63,0},36,0,35},
        {{ 382, 88,0},42,0,38},
    }));

    // Cross near the crown of Halyard for mast clearance. The Great Heron turns at y=2442.
    out.push_back(craftCourse("Halyard Run","Aim between the two towers. Save a bottle for the long run past the Skyport.",2,1,0,{
        {{-2980,2910,0},60,0,46},
        {{-2720,2864,0},56,0,61},
        {{-2470,2772,0},54,0,66},
        {{-2210,2662,0},48,0,64},
        {{-1990,2582,0},41,0,60},
        {{-1770,2542,0},39,0,62},
        {{-1470,2530,0},36,0,68},
        {{-1120,2568,0},36,0,69},
        {{ -790,2592,0},34,0,67},
        {{ -510,2562,0},32,0,66},
        {{ -220,2522,0},33,0,68},
        {{  105,2525,0},35,0,70},
        {{  450,2560,0},32,0,72},
        {{  815,2582,0},31,0,71},
        {{ 1140,2566,0},33,0,72},
        {{ 1470,2539,0},36,0,74},
        {{ 1760,2535,0},42,0,76},
    }));

    // Both ramp toes lie inside the approach gates. Keep the racing line on the flat
    // south of each lip so a displacement hull can take both laps without a jump.
    out.push_back(craftCourse("Ramp Relay","Take the big ramp west and the small one east, or pass both on the south side.",3,2,0,{
        {{ 155,542,0},29,0,42},
        {{ 295,542,0},26,0,39},
        {{ 400,542,0},19,0,30},
        {{ 453,564,0},17,0,27},
        {{ 475,617,0},16,0,26},
        {{ 453,670,0},18,0,27},
        {{ 400,692,0},42,0,31},
        {{ 190,692,0},42,0,43},
        {{  58,692,0},21,0,42},
        {{ -62,692,0},19,0,37},
        {{-137,692,0},17,0,30},
        {{-190,670,0},16,0,27},
        {{-212,617,0},15,0,26},
        {{-190,564,0},17,0,27},
        {{-137,542,0},21,0,31},
        {{ -68,542,0},42,0,35},
        {{  77,542,0},42,0,41},
        {{ 155,542,0},29,0,42},
    }));

    // Round the Speedway on its seaward side. Neither of its low road crossings
    // has the air draft for the two sailing boats or the Sable Star.
    out.push_back(craftCourse("Paddock Point","Carry speed past the campsites. Turn in early for the long right around the grandstands.",3,1,0,{
        {{3070,2575,0},52,0,49},
        {{3350,2555,0},49,0,66},
        {{3660,2550,0},45,0,74},
        {{3970,2580,0},39,0,69},
        {{4210,2640,0},36,0,62},
        {{4410,2740,0},34,0,56},
        {{4580,2900,0},33,0,55},
        {{4670,3090,0},30,0,55},
        {{4695,3310,0},28,0,63},
        {{4670,3520,0},29,0,57},
        {{4590,3715,0},31,0,54},
        {{4460,3880,0},33,0,55},
        {{4280,4020,0},30,0,57},
        {{4070,4105,0},29,0,61},
        {{3840,4170,0},28,0,65},
        {{3570,4160,0},30,0,68},
        {{3300,4095,0},28,0,66},
        {{3000,4115,0},32,0,71},
        {{2690,4230,0},39,0,77},
    }));

    // Through the speed trap, round the end of the slalom and back between the
    // liner and the buoys. Only the western opening of High Bridge clears a tall rig.
    out.push_back(craftCourse("Liner Turn","Brake after the speed trap. Round the slalom and pass west of the High Bridge tower.",4,1,0,{
        // Leave room behind the longest yacht for the chase camera to clear the bridge stays.
        {{-492,1456,0},16,0,32},
        {{-492,1596,0},26,0,41},
        {{-492,1690,0},19,0,38},
        {{-492,1780,0},17,0,30},
        {{-512,1842,0},16,0,28},
        {{-564,1880,0},15,0,27},
        {{-630,1880,0},15,0,27},
        {{-683,1842,0},14,0,28},
        {{-703,1780,0},13,0,30},
        {{-699,1670,0},12,0,34},
        {{-693,1540,0},13,0,37},
        {{-685,1410,0},14,0,39},
        {{-665,1240,0},21,0,45},
    }));

    // Enter Sounding through its east bowstring. Pass twice beneath the main
    // arch, using opposite sides of the marked span for the island hairpin.
    out.push_back(craftCourse("Sounding Hook","Slip under the east bow, then double back under the main arch. Leave room for the stern.",5,1,0,{
        {{ 622,1160,0},24,0,34},
        {{ 622,1000,0},18,0,41},
        {{ 622, 860,0},16,0,37},
        {{ 604, 768,0},17,0,32},
        {{ 553, 690,0},16,0,30},
        {{ 478, 639,0},15,0,32},
        {{ 390, 622,0},19,0,39},
        {{ 224, 622,0},18,0,41},
        {{  92, 622,0},17,0,31},
        {{  36, 637,0},15,0,27},
        {{  -3, 677,0},14,0,26},
        {{ -17, 731,0},13,0,25},
        {{ -32, 778,0},15,0,23},
        {{ -72, 807,0},16,0,22},
        {{-122, 807,0},16,0,22},
        {{-162, 778,0},15,0,23},
        {{-177, 731,0},13,0,25},
        {{-177, 642,0},14,0,28},
        {{-195, 568,0},16,0,29},
        {{-244, 513,0},17,0,30},
        {{-315, 481,0},18,0,34},
        {{-404, 459,0},17,0,38},
        {{-538, 446,0},20,0,44},
    }));

    out.push_back(craftCourse("Runway Fox","The runner swings wide off the runway. Cut across the first bend to meet them.",1,1,90,{
        {{-2260,3320,0},38,0,35},
        {{-2260,3540,0},35,0,38},
        {{-2300,3710,0},32,0,32},
        {{-2400,3840,0},29,0,29},
        {{-2550,3900,0},29,0,30},
        {{-2710,3880,0},32,0,32},
        {{-2880,3790,0},35,0,35},
        {{-3000,3640,0},36,0,36},
        {{-3050,3460,0},35,0,34},
        {{-3020,3310,0},31,0,30},
        {{-2920,3200,0},30,0,29},
        {{-2780,3160,0},30,0,31},
        {{-2610,3160,0},31,0,35},
        {{-2460,3140,0},29,0,32},
        {{-2360,3160,0},28,0,29},
        {{-2285,3225,0},30,0,28},
        {{-2260,3320,0},38,0,35},
    }));

    // Keep the return leg north of the Great Heron all the way back to Breakwater.
    out.push_back(craftCourse("Kiln Cut","Aim just off the salvage yard. Meet the runner as they turn back along the ferry lane.",3,1,65,{
        {{ 625,1800,0},25,0,39},
        {{ 790,1800,0},21,0,46},
        {{ 950,1840,0},19,0,43},
        {{1070,1855,0},18,0,38},
        {{1150,1885,0},16,0,33},
        {{1199,1950,0},15,0,29},
        {{1200,2025,0},15,0,27},
        {{1150,2085,0},16,0,28},
        {{1074,2102,0},18,0,30},
        {{ 990,2070,0},19,0,35},
        {{ 860,1980,0},18,0,41},
        {{ 735,1935,0},16,0,39},
        {{ 565,1930,0},17,0,30},
        {{ 519,1911,0},15,0,25},
        {{ 500,1865,0},14,0,23},
        {{ 519,1819,0},15,0,25},
        {{ 565,1800,0},18,0,31},
        {{ 625,1800,0},25,0,39},
    }));

    // Two oblique crossings through the 50 m gap in Tidemark. Keep the chords
    // straight through the opening and put the turns well clear of its piles.
    out.push_back(craftCourse("Double Cross","The runner cuts through Tidemark Gap twice. Turn back early to catch the second crossing.",5,1,48,{
        {{-225, 206,0},22,0,37},
        {{ -65, 206,0},20,0,43},
        {{  65, 206,0},18,0,39},
        {{ 140, 177,0},16,0,31},
        {{ 170, 119,0},15,0,28},
        {{ 157,  61,0},15,0,27},
        {{ 104,  20,0},17,0,32},
        {{  24,   0,0},17,0,36},
        {{ -65, -32,0},14,0,34},
        {{-145,-104,0},14,0,29},
        {{-171,-146,0},15,0,23},
        {{-164,-191,0},16,0,22},
        {{-130,-221,0},15,0,22},
        {{ -80,-221,0},15,0,22},
        {{ -46,-191,0},16,0,22},
        {{ -39,-146,0},15,0,23},
        {{ -65,-104,0},14,0,29},
        {{-145, -32,0},14,0,34},
        {{-234,   0,0},16,0,36},
        {{-300,  23,0},17,0,30},
        {{-342,  68,0},16,0,27},
        {{-350, 123,0},15,0,26},
        {{-325, 168,0},15,0,27},
        {{-281, 197,0},17,0,32},
        {{-225, 206,0},22,0,37},
    }));
}

} // namespace night
