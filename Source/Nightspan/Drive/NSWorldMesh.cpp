#include "NSGame.h"

namespace night {

void indexFixtures(City& city) {
    // Reuse the generators so collision and artwork share the same road
    // stations, side, signs, clearance tests and deterministic variants.
    for (auto& [key, cell] : city.cells) {
        Tile plan;
        cell.fixtures.clear();
        cell.curbs.clear();
        plan.mesh.layout = &cell;
        roadGeometry(plan, city, cell, 2);
        streetFurniture(plan, city, cell, 0);
        streetProps(plan, city, cell, 0);
    }
}

Tile buildTile(const City& city, const Cell& cell, int detail) {
    Tile result;
    terrainGeometry(result, city, cell, detail);
    roadGeometry(result, city, cell, detail);
    structureGeometry(result, city, cell, detail);
    quayGeometry(result, city, cell, detail);
    streetProps(result, city, cell, detail);
    skylineGeometry(result, city, cell, detail);
    elevatedTransit(result, city, cell, detail);
    streetFurniture(result, city, cell, detail);
    for (const int id : cell.lots) {
        const Lot& lot = city.lots[id];
        if (lot.landmark == Landmark::None) {
            buildingGeometry(result, lot, detail);
            shopGeometry(result, lot, detail);
            campaignGeometry(result, lot, detail);
        } else {
            landmarkGeometry(result, lot, detail);
        }
    }
    storyGeometry(result, city, cell, detail);
    return result;
}

} // namespace night
