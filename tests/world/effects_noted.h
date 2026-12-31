// Notes what ours fires once, in place of src/game/graphics/shared_effects.cpp, for a probe that includes this. effects_noted.py has the original's side.
#pragma once
#include <bit>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "game/graphics/held_effect.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shared_effects.h"

namespace {

struct Noted {
    std::string line;                                // the file, where, and how fast
    std::unique_ptr<msr::game::HeldEffect> held = std::make_unique<msr::game::HeldEffect>();
    std::vector<float> color;
};
std::vector<Noted> noted;

void add_number(std::string& to, float value) {
    char text[10];
    std::snprintf(text, sizeof text, " %x", std::bit_cast<uint32_t>(value));
    to += text;
}

void say_effect(Noted& each) {
    msr::game::EffectObject& object = each.held->m_object;
    const msr::Vector3 scale = object.m_place.scale();
    const msr::game::Bounds& sphere = object.m_bounds;
    for (const float value : {scale.x, scale.y, scale.z}) add_number(each.line, value);
    each.line += object.m_can_be_unseen ? " 1" : " 0";
    for (const float value : {sphere.m_radius, sphere.m_center.x, sphere.m_center.y, sphere.m_center.z}) add_number(each.line, value);
    for (const float value : each.color) add_number(each.line, value);
}

void say_effects() {
    for (Noted& each : noted) say_effect(each), std::puts(each.line.c_str());
    noted.clear();
}

}  // namespace

namespace msr::game {

EffectPool::~EffectPool() = default;
SharedEffects::~SharedEffects() = default;
void SharedEffects::make_ahead(const StringId&, uint32_t, bool) {}
void SharedEffects::drop(const StringId&) {}
void SharedEffects::step() {}
void SharedEffects::end_all() {}
HeldEffect* SharedEffects::fire(const StringId& name, const Vector3& place, const Vector3& angles, float speed, const Vector3& scale) {
    Noted& each = noted.emplace_back();
    each.line = std::string("fired ") + name.c_str();
    for (const float value : {place.x, place.y, place.z, angles.x, angles.y, angles.z, speed}) add_number(each.line, value);
    each.held->m_marks = kNoPass;
    each.held->m_object.m_place.take_scale(scale);
    return each.held.get();
}
HeldEffect* SharedEffects::take(const StringId&, bool, EffectKind) { return nullptr; }
HeldEffect* SharedEffects::make_cover(const StringId&, bool) { return nullptr; }
HeldEffect* SharedEffects::hurt_cover() { return nullptr; }
HeldEffect* SharedEffects::struck_cover() { return nullptr; }
HeldEffect* SharedEffects::loss_cover(bool) { return nullptr; }
void SharedEffects::let_fly(HeldEffect*) {}
void SharedEffects::give_back(HeldEffect*) {}
void SharedEffects::begin(HeldEffect*) {}
void tint(HeldEffect* effect, const float (&color)[4]) {
    for (Noted& each : noted)
        if (each.held.get() == effect) each.color.assign(color, color + 4);
}
SharedEffects& shared_effects() {
    static SharedEffects effects;
    return effects;
}
void end_shared_effects() {}

}  // namespace msr::game
