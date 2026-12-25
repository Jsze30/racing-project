#include "NSMesh.h"

namespace night {
namespace {

// Night and braking switch the material on the original lens cells, including their
// bevels and high-mounted strips. Keep only those faces for the moving batch, dim and bright.
const std::array<Mesh,2>& tailLenses(Model model, const Mesh* neutral = nullptr) {
    static thread_local std::array<std::array<Mesh,2>,ModelCount> lenses;
    auto& lens = lenses[static_cast<std::size_t>(model)];
    if (!lens[1].empty()) return lens;

    Mesh fallback, dim, on;
    Vehicle v{.model = model};
    if (!neutral) movingParts({fallback},v,false);
    const Mesh& off = neutral ? *neutral : fallback;
    movingParts({dim},v,true);
    v.braking = true;
    movingParts({on},v,true);
    if (on.vertices.size() != off.vertices.size() || on.indices != off.indices) return lens;

    std::vector<std::uint32_t> remap(on.vertices.size());
    for (std::size_t i = 0; i < on.indices.size(); i += 3) {
        const auto first = on.indices[i];
        const auto& face = on.vertices[first];
        // Skip the back and sides of enclosed strips on the Stingray.
        if (face.n.x >= 0 || face.mat.glow <= off.vertices[first].mat.glow) continue;
        for (int j = 0; j < 3; ++j) {
            const auto index = on.indices[i+j];
            auto& slot = remap[index];
            if (!slot) {
                lens[0].vertices.push_back(dim.vertices[index]);
                lens[1].vertices.push_back(on.vertices[index]);
                // Clear the baked lens without opening seams along its bevels.
                for (Mesh& mesh : lens) mesh.vertices.back().p.x -= .0015f;
                slot = static_cast<std::uint32_t>(lens[1].vertices.size());
            }
            for (Mesh& mesh : lens) mesh.indices.push_back(slot-1);
        }
    }
    return lens;
}

} // namespace

Mesh rivalParts(Model model, int finish, bool thrown) {
    const Spec& s = spec(model);
    Vehicle v{.model = s.model, .rpm = s.idle};
    if (thrown) v.rider.time = 0;
    Mesh parts;
    const Geo body{parts};
    // vehicleMesh already owns fixed trim and the seat, with helmet and legs apart.
    movingParts(body,v,false);
    tailLenses(s.model,&parts); // Prime the cache during the body bake.
    if (s.bike) {
        liveCabin(body,v,false);
        switch (model) {
        case Model::Kite: kiteSuspension(body,v); break;
        case Model::Wraith: wraithSuspension(body,v); break;
        case Model::Marlin: marlinSuspension(body,v); break;
        case Model::Aster: asterSuspension(body,v); break;
        case Model::Brontide: brontideSuspension(body,v); break;
        case Model::GoldWing: goldWingSuspension(body,v); break;
        default: break;
        }
    }
    if (finish) {
        const RGB enamel = paintColor(model,finish);
        for (auto& vertex : parts.vertices)
            if (vertex.mat.color == s.color) vertex.mat.color = enamel;
    }
    return parts;
}

const Mesh& rivalLamps(Model model, bool braking) { return tailLenses(spec(model).model)[braking]; }

} // namespace night
