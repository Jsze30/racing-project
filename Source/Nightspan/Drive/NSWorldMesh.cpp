#include "NSGame.h"

namespace night {

static void yards(Tile& tile,const City& city,const Cell& cell,int detail) {
    for (const Lot& lot : cell.yards) {
        switch (lot.use) {
            case Lot::Use::Loading: loadingGeometry(tile,city,lot,detail); break;
            case Lot::Use::Parking: parkingGeometry(tile,city,lot,detail); break;
            case Lot::Use::Court: courtGeometry(tile,city,lot,detail); break;
            case Lot::Use::Alley: alleyGeometry(tile,city,lot,detail); break;
            case Lot::Use::Building:
            case Lot::Use::Infill: break; // Infill uses the existing building index.
        }
    }
}

void indexFixtures(City& city) {
    // Reuse the generators so collision and artwork share the same road
    // stations, side, signs, clearance tests and deterministic variants.
    for (auto& [key, cell] : city.cells) {
        Tile plan;
        cell.fixtures.clear();
        cell.yards.clear();
        cell.curbs.clear();
        cell.ground.clear();
        plan.mesh.layout = &cell;
        terrainGeometry(plan, city, cell, 0);
        roadGeometry(plan, city, cell, 2);
        structureGeometry(plan, city, cell, 0);
        quayGeometry(plan, city, cell, 0);
        skylineGeometry(plan, city, cell, 0);
        for (int id : cell.lots) {
            const Lot& lot = city.lots[id];
            if (lot.landmark != Landmark::None) landmarkGeometry(plan, lot, 0);
        }
        streetFurniture(plan, city, cell, 0);
        streetProps(plan, city, cell, 0);
    }
    // All neighboring terrain and street furniture must be known before
    // allocating the gaps left between buildings and pedestrian approaches.
    buildYards(city);
    for (auto& [key, cell] : city.cells) {
        Tile plan;
        plan.mesh.layout = &cell;
        yards(plan,city,cell,0);
    }
}

Tile buildTile(const City& city, const Cell& cell, int detail, std::span<const Breakage> broken) {
    Tile result;
    result.mesh.broken = broken;
    terrainGeometry(result, city, cell, detail);
    roadGeometry(result, city, cell, detail);
    structureGeometry(result, city, cell, detail);
    spanGeometry(result, city, cell, detail);
    quayGeometry(result, city, cell, detail);
    streetProps(result, city, cell, detail);
    yards(result,city,cell,detail);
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
    result.mesh.broken = {};
    return result;
}

} // namespace night
