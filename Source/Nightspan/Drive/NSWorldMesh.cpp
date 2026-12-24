#include "NSGame.h"

namespace night {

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
