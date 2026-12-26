// A material drawn over models that are there already: which, and how they are drawn meanwhile. docs/effects.md, "A material over other models".
#pragma once
#include <vector>

#include "game/graphics/model_object.h"

namespace msr::game {

struct CoveredModel {
    static constexpr uint32_t k3dsSize = 0x08;

    ModelObject* m_model;                              // +0x00
    StringId m_part;                                   // +0x04, only its meshes of that name; empty: all
};

// What draws it: the models' own meshes once more, in this material. Vtable 0x006E7958.
struct ModelCover {
    static constexpr uint32_t k3dsSize = 0x30;

    void set_material(Material* material);             // whose first color goes by m_color from now on, unless an animation moves it. @ 0x00576AE4
    // One that writes depth is drawn first, and the model then only where it is as near as that: it shows where the material did.
    void lay_on(ModelObject& model, const StringId& part);   // @ 0x0021C1C4, and in 0x00212C44
    void take_off(const ModelObject& model);           // in 0x00209B04
    void take_off_all();                               // @ 0x00217874
    // Before and after one is drawn: a part alone, then again what showed. One that is gone is taken off, null.
    ModelObject* begin(uint32_t index);                // @ 0x005DF660
    void end(uint32_t index);                          // @ 0x005DF78C

    Material* m_material = nullptr;                    // +0x04
    std::vector<CoveredModel> m_covered;               // +0x08
    float m_color[4]{};                                // +0x20
};

}  // namespace msr::game
