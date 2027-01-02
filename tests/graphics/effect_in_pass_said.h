// How an effect that stands in a pass is, its object, its item and itself, said for effect_in_pass.py and shared_effects.py.
#pragma once
#include "effects_said.h"
#include "game/graphics/effect_in_pass.h"

namespace {

template <class... T> void say_bits(const char* what, T... x) { std::printf("%s", what), (std::printf(" %x", bits(x)), ...), std::puts(""); }

void say_place(const char* what, ObjectPlace place) { std::printf("%s %x\n", what, checksum(&place.matrix(), 64)); }

void say_bounds(const Bounds& b) {
    std::printf("bounds %x %x %x %x %d %d %d %d %d %x\n", bits(b.m_radius), bits(b.m_center.x), bits(b.m_center.y), bits(b.m_center.z), b.m_whole_radius, b.m_whole_center[0], b.m_whole_center[1],
                b.m_whole_center[2], b.m_has_none, checksum(b.m14, 16));
}

void say(EffectInPass& one) {
    const EffectItem& item = *one.m_item;
    const ParticleSystem& effect = *item.effect();
    std::printf("object %d %d %d %d %d %d %d\n", one.m_seen, one.m_can_be_unseen, one.m_shown, one.m_on, one.m_moved, one.m_first, one.m_off_at_end);
    say_bits("numbers", one.m_left, one.m_alpha, one.m_fade_left, one.m_until_turned);
    say_place("place", one.m_place), say_bounds(one.m_bounds);
    std::printf("item %d %d %d %d\n", item.m_shown, item.m_turns_ahead, item.m_can_turn, item.m_changed);
    say_place("place", item.m_place), say_bounds(item.m_bounds);
    std::printf("effect at %x\n", checksum(&effect.m_place, 64));
    for (const ParticleSet& set : effect.m_sets)
        std::printf("set at %x %x %x %x\n", checksum(&set.m_place, 64), checksum(&set.m_back, 64), checksum(&set.m_mesh.m_middle_in_model, 12), checksum(&set.m_mesh.m_parts[0].m_rows[0], 48));
    for (const Material& material : effect.m_materials) {
        std::printf("material");
        for (const auto& bytes : material.m_mix_bytes) std::printf(" %x %x %x %x", bytes[0], bytes[1], bytes[2], bytes[3]);
        std::puts("");
    }
    say(effect);
}

}  // namespace
