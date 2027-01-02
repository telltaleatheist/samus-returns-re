// Ours of the materials over models that test_world_pass.py gives.
#include "../tests/graphics/world_given.h"
#include "game/graphics/cover_in_pass.h"

using namespace msr;
using namespace msr::game;

namespace {
// Room for one of ours that nothing makes or ends.
template <class T> struct Made {
    alignas(T) unsigned char room[sizeof(T)]{};
    T& operator*() { return *reinterpret_cast<T*>(room); }
};
}  // namespace

DrawnItem* msr::cover_of(const DrawnItem& item, uint32_t which) {
    static Made<CoverItem> covers[32];
    static Made<Material> materials[32];
    const auto& given = *reinterpret_cast<const CoverGiven*>(item.m_holder);
    Material& m = *materials[which];
    m.m_mix[0] = given.m_material->m_color->m_parts, m.m_number = given.m_material->m_number;
    m.m_state.flags = given.m_material->m_flags, m.m_state.depth_write = given.m_material->m_depth_write;
    CoverItem& ours = *covers[which];
    ours.m_kind = kEffectItem, ours.m_part = item.m_part, ours.m_holder = reinterpret_cast<ItemHolder*>(&ours);
    ours.m_cover.m_material = &m, ours.m_cover.m_covered.resize(given.m_count);
    return &ours;
}
