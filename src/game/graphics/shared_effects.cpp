#include "game/graphics/shared_effects.h"

#include <algorithm>
#include <initializer_list>

#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/scene.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/surroundings.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

namespace {

std::unique_ptr<SharedEffects> effects;

// Where an effect's textures are looked for, for as long as this is there. The original means to push "textures/" beside the effect's file too, but its text for that comes out empty
// (0x0016E6A4 frees it and gets the same place again): docs/effects.md, "In the scene".
class EffectFolders {
 public:
    explicit EffectFolders(std::initializer_list<const char*> folders = {"system/fx/textures/", "system/fx/textures/additional/", ""}) : resources_(g_shader_list->resources()), count_(folders.size()) {
        for (const char* folder : folders) resources_.push_folder(StringId(folder));
    }
    ~EffectFolders() {
        for (size_t i = 0; i < count_; ++i) resources_.pop_folder();
    }
    EffectFolders(const EffectFolders&) = delete;
    EffectFolders& operator=(const EffectFolders&) = delete;

 private:
    resource::ResourceManager& resources_;
    size_t count_;
};

bool is_drawing() { return g_shader_list && g_frame_drawing; }   // the tests without drawing have no effects

}  // namespace

EffectPool::~EffectPool() {
    for (HeldEffect* const each : m_effects) delete_held(each, kPassWorld);
}

HeldEffect* EffectPool::take() {
    for (uint32_t i = 0; i < m_effects.size(); ++i) {
        if (m_taken >> i & 1) continue;
        m_effects[i]->m_object.restart();
        m_taken |= 1u << i;
        return m_effects[i];
    }
    return nullptr;
}

bool EffectPool::give_back(HeldEffect* effect) {
    const auto at = std::ranges::find(m_effects, effect);
    if (at == m_effects.end()) return false;
    effect->set_on(false);
    m_taken &= ~(1u << (at - m_effects.begin()));
    return true;
}

// As the original has it: the first bit that is set is the one past the last effect's.
bool EffectPool::is_whole() const {
    uint32_t free = 0;
    while (free < kMost && !(m_taken >> free & 1)) ++free;
    return free == m_effects.size();
}

SharedEffects::~SharedEffects() {
    for (HeldEffect* const each : {m_hurt, m_struck, m_loss[0], m_loss[1]})
        if (each) give_back(each);
    end_all();
}

void SharedEffects::make_ahead(const StringId& name, uint32_t count, bool more) {
    if (!is_drawing()) return;
    std::unique_ptr<EffectPool>& pool = m_pools[name.hash()];
    if (!pool) pool = std::make_unique<EffectPool>();
    ++pool->m_uses;
    const EffectFolders folders;
    if (more) count = std::min(count + uint32_t(pool->m_effects.size()), EffectPool::kMost);
    while (pool->m_effects.size() < count) {
        HeldEffect* const made = hold_effect(name, kPassWorld);
        if (made) made->set_on(false), pool->m_taken &= ~(1u << pool->m_effects.size());
        pool->m_effects.push_back(made);
    }
}

HeldEffect* SharedEffects::take(const StringId& name, bool made_ahead, EffectKind kind) {
    if (!is_drawing()) return nullptr;
    const auto pool = made_ahead ? m_pools.find(name.hash()) : m_pools.end();
    if (HeldEffect* const free = pool != m_pools.end() ? pool->second->take() : nullptr) return free;
    const EffectFolders folders;
    return hold_effect(name, kPassWorld, kind);
}

HeldEffect* SharedEffects::make_cover(const StringId& name, bool in_pass) {
    if (!is_drawing()) return nullptr;
    const EffectFolders folders{"system/fx/textures/", "system/engine/models/textures/"};
    return hold_effect(name, in_pass ? kPassWorld : -1, EffectKind::kCover);
}

HeldEffect* SharedEffects::hurt_cover() {
    static const StringId kFile("system/engine/models/damage.bcmdl");
    if (!m_hurt) m_hurt = make_cover(kFile, true);
    return m_hurt;
}

HeldEffect* SharedEffects::struck_cover() {
    static const StringId kFile("system/engine/models/immune.bcmdl");
    if (!m_struck) m_struck = make_cover(kFile, true);
    return m_struck;
}

HeldEffect* SharedEffects::loss_cover(bool from_right) {
    static const StringId kFiles[] = {StringId("system/engine/models/sedisolve.bcmdl"), StringId("system/engine/models/sedisolver.bcmdl")};
    HeldEffect*& its = m_loss[from_right];
    if (!its) its = make_cover(kFiles[from_right], true);
    return its;
}

void SharedEffects::begin(HeldEffect* effect) {
    effect->set_on(true);
    if (ParticleSystem* const its = effect->m_object.particles()) its->set_emits(true);   // FIX (A): without particles the original writes through null
    let_fly(effect);
}

void SharedEffects::let_fly(HeldEffect* effect) { m_fired.push_back(effect); }

HeldEffect* SharedEffects::fire(const StringId& name, const Vector3& place, const Vector3& angles, float speed, const Vector3& scale) {
    HeldEffect* const fired = take(name);
    if (!fired) return nullptr;
    EffectObject& object = fired->m_object;
    fired->set_place(place);
    fired->set_angles(angles);
    object.set_scale(scale);
    object.m_with_scene = speed != 1.0f;
    object.m_least_speed = speed;
    begin(fired);
    return fired;
}

// One color for all materials of the effect: what one was given the next one is given its own over.
void tint(HeldEffect* held, const float (&color)[4]) {
    ParticleSystem* const effect = held ? held->m_object.particles() : nullptr;
    if (!effect) return;                             // FIX (A): without an effect the original reads through null
    for (uint32_t i = 0; i < effect->m_materials.size(); ++i) {
        const float (&much)[4] = *reinterpret_cast<const float (*)[4]>(effect->m_materials[i].m_mix[2]);
        const float (&now)[4] = *reinterpret_cast<const float (*)[4]>(effect->m_materials[i].m_mix[0]);
        if (!(much[3] > 0)) continue;
        float mixed[4];
        mix(now, color, much[3], mixed);
        effect->set_mix_color(i, 0, mixed);
    }
}

void SharedEffects::give_back(HeldEffect* effect) {
    end_following(*effect);
    effect->m_attachment.let_go();
    for (const auto& [name, pool] : m_pools) {
        if (effect->m_file->name() != name) continue;
        if (!pool->give_back(effect)) break;
        if (pool->m_uses == 0 && pool->is_whole()) m_unused.push_back(name);
        return;
    }
    delete_held(effect, kPassWorld);
}

void SharedEffects::step() {
    for (size_t i = 0; i < m_fired.size();) {
        HeldEffect* const each = m_fired[i];
        if (each->m_object.is_alive()) {
            ++i;
            continue;
        }
        m_fired.erase(m_fired.begin() + ptrdiff_t(i));
        give_back(each);
    }
    m_electric_ground.step();
    drop_unused();
}

void SharedEffects::end_all() {
    for (HeldEffect* const each : m_fired) give_back(each);
    m_fired.clear();
    drop_unused();
}

void SharedEffects::drop(const StringId& name) { drop_pool(name.hash()); }

void SharedEffects::drop_pool(uint32_t name) {
    const auto at = m_pools.find(name);
    if (at == m_pools.end()) return;
    EffectPool& pool = *at->second;
    if (pool.m_uses != 0) --pool.m_uses;
    if (pool.m_uses == 0 && pool.is_whole()) m_pools.erase(at);
}

void SharedEffects::drop_unused() {
    for (const uint32_t name : m_unused) drop_pool(name);
    m_unused.clear();
}

SharedEffects& shared_effects() {
    if (!effects) effects = std::make_unique<SharedEffects>();
    return *effects;
}

void end_shared_effects() { effects.reset(); }

}  // namespace msr::game
