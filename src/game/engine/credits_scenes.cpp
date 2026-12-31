// The small scenes behind the names of the credits. docs/game-object.md, "CREDITS".
#include "game/engine/credits_scenes.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_steps.h"
#include "game/graphics/camera_animation.h"
#include "game/graphics/drawer.h"
#include "game/graphics/held_model.h"
#include "game/graphics/scene_layers.h"
#include "game/input/input_devices.h"
#include "game/math/directions.h"
#include "game/math/quaternion.h"
#include "game/world/actor_classes.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/samus_model.h"
#include "game/world/shared_animations.h"
#include "game/world/sub_areas.h"

namespace msr::game {

namespace {

using crt::canonical;
using Actor = CreditsScenes::Actor;
using Scene = CreditsScenes::Scene;

constexpr float kPi = 0x1.921fb6p+1f, kOne180th = 0x1.6c16c2p-8f, kDegrees = 0x1.ca5dc2p+5f;

float squared(const Vector3& v) { return v.x * v.x + v.y * v.y + v.z * v.z; }
Vector3 times(const Vector3& v, float by) { return {v.x * by, v.y * by, v.z * by}; }
Vector3 nearly_one_long(const Vector3& v) { return times(v, 1.0f / (std::sqrt(squared(v)) + 0.0001f)); }

// @ 0x0013E15C
float within_one(float x) { return !(x > 0) ? 0 : x >= 1 ? 1 : x; }

bool is_black(const Vector3& color) {
    constexpr float kOff = 0.001f;                   // at 0x006C85A0
    return std::fabs(color.x) <= kOff && std::fabs(color.y) <= kOff && std::fabs(color.z) <= kOff;
}

// Whether no row of the turn is off by more than 0.01. @ 0x00522E44, for each
bool is_like(const Matrix& a, const Matrix& b) {
    constexpr float kOff = 0.01f;
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            if (const float x = a.rows[row][column], y = b.rows[row][column]; !(x - kOff <= y && y <= x + kOff)) return false;
    return true;
}

bool has(const StringId& name, const char* part) { return std::strstr(name.c_str(), part); }   // @ 0x001D9394

// Which of the cannon's four parts are seen; the others keep what they were.
void show_weapon(HeldModel& model, const StringId& weapon) {
    // @ 0x00707F68, 0x00707F74, 0x00707F6C, 0x00707F70
    static const StringId kMissile("C01_Missile_Ch"), kSuperMissile("C01_SuperMissile_Ch"), kShut("C01_MuzzleClosed_Ch"), kOpen("C01_MuzzleOpened_Ch");
    if (weapon.empty()) return;
    const bool is_super = has(weapon, "Super"), is_missile = !is_super && has(weapon, "Missile");
    if (is_super) model.show_part(kSuperMissile, true);
    else model.show_part(kMissile, is_missile);
    if (!is_super && !is_missile) model.show_part(kSuperMissile, false);
    model.show_part(kOpen, is_super || is_missile);
    model.show_part(kShut, !is_super && !is_missile);
}

void hide_parts(HeldModel& model, const String& names) {
    const std::string all = names.c_str();
    for (size_t at = 0; at < all.size();) {
        const size_t end = std::min(all.find('|', at), all.size());
        model.show_part(StringId(all.substr(at, end - at).c_str()), false);
        at = end + 1;
    }
}

void dress(CEntity& entity, const Actor& as) {
    static const StringId kCannon("MP_SamusMtl00_31");   // @ 0x00708958
    auto* const updater = dynamic_cast<CModelUpdaterComponent*>(entity.way(Way::kModelUpdater));
    if (!updater) return;
    if (!as.m_model.empty())
        if (auto* const its = dynamic_cast<CMultiModelUpdaterComponent*>(updater)) its->use_model(as.m_model.c_str());
    HeldModel* const held = updater->m_held;
    if (held) {
        held->m_object.set_can_be_unseen(false);
        held->set_shown(true);
        show_weapon(*held, as.m_weapon);
        hide_parts(*held, as.m_hidden_parts);
    }
    if (held && !is_black(as.m_gun_color) && dynamic_cast<CSamusModelUpdaterComponent*>(updater)) {
        const float color[4] = {within_one(as.m_gun_color.x), within_one(as.m_gun_color.y), within_one(as.m_gun_color.z), 1};
        held->m_object.m_item->set_mix_color(kCannon, 0, color);   // 0x0040480C
    }
}

void look_at(const Scene& scene) {
    CCameraComponent* const camera = game_camera(game_entities());
    if (!camera || !camera->m_camera) return;
    SceneCamera& its = camera->m_camera->m_object;
    CameraView& view = *its.m_view;
    view.look_back(field_across(scene.m_field * kDegrees), 1, 10000);
    its.m_refilled = true;
    its.set_place(scene.m_eye);
    its.look_along(scene.m_ahead);
    const Vector3 ahead = times(scene.m_ahead, scene.m_distance);
    its.look_at({scene.m_eye.x + ahead.x, scene.m_eye.y + ahead.y, scene.m_eye.z + ahead.z});
    view.set_m44(scene.m_distance);
    view.m_roll = scene.m_roll;
    its.m_refilled = true;
    g_drawer->m_slanted_view = -1;                   // it sees as far when it looks aslant. 0x0019B320
}

}  // namespace

void CreditsScenes::add(const StringId& camera, float most_aside, float most_up, float seconds, const StringId& look, std::vector<Actor> actors) {
    if (!g_shared_animations) return;
    const auto file = KeptCameraAnimation::load(g_shared_animations->resources(), camera);
    if (!file) return;
    Scene made;
    Vector3 target{0, 0, 0}, up{0, 1, 0};
    file->at(0, 0, made.m_eye, target, made.m_field, made.m_roll);
    file->up_at(0, 0, up);
    const Vector3 way{target.x - made.m_eye.x, target.y - made.m_eye.y, target.z - made.m_eye.z};
    made.m_distance = std::sqrt(squared(way));
    const Vector3 ahead = times(way, 1.0f / made.m_distance);
    made.m_ahead = nearly_one_long(ahead);
    made.m_up = nearly_one_long(up);
    made.m_right = nearly_one_long({ahead.y * up.z - ahead.z * up.y, ahead.z * up.x - ahead.x * up.z, ahead.x * up.y - ahead.y * up.x});
    made.m_actors = std::move(actors);
    made.m_look = look;
    made.m_most_aside = most_aside * kPi * kOne180th;
    made.m_most_up = most_up * kPi * kOne180th;
    made.m_seconds = seconds;
    m_scenes.push_back(std::move(made));
}

void CreditsScenes::begin() {
    EntityLists& lists = game_entities();
    if (!lists.camera()) make_camera_entity(lists, "MainCamera");
    if (!g_actor_classes) return;
    const auto make = [this, &lists](const StringId& actor, const char* file, const char* name) {
        if (made(actor)) return;
        CCharClass* const its = g_actor_classes->use(actor, file);
        if (!its) return;                            // FIX (A): the original reads through null
        CEntity* const entity = make_entity(lists, name, its, kBeginsPlay | kFlag118);
        g_actor_classes->let_go(*its);
        if (!entity) return;
        entity->show(false);
        m_made.emplace_back(actor, entity);
    };
    for (const Scene& scene : m_scenes)
        for (const Actor& each : scene.m_actors)
            make(each.m_name, each.m_file.c_str(), each.m_name.c_str());
    make(StringId(kRewardSamus), "actors/characters/samusrewards/charclasses/samusrewards.bmsad", "REWARDS_SAMUS");
    make(StringId(kZeroSamus), "actors/characters/samuszerorewards/charclasses/samuszerorewards.bmsad", "REWARDS_ZERO_SAMUS");
}

CEntity* CreditsScenes::made(const StringId& name) const {
    const auto its = std::ranges::find(m_made, name, &std::pair<StringId, CEntity*>::first);
    return its == m_made.end() ? nullptr : its->second;
}

void CreditsScenes::hide() {
    if (m_alone) m_alone->show(false);
    m_alone = nullptr;
    for (CEntity* const each : m_shown) each->show(false);
    m_shown.clear();
}

void CreditsScenes::put_up(int32_t number) {
    static const StringId kTree("system/animtrees/base.bmsat");   // @ 0x0075F9C0
    if (number < 0 || number >= count()) return;
    hide();
    const Scene& scene = m_scenes[static_cast<size_t>(number)];
    m_turned = scale_matrix(1, 1, 1);
    choose_look(scene.m_look, true, false);
    for (const Actor& each : scene.m_actors) {
        CEntity* const its = made(each.m_name);
        if (!its) continue;
        CEntity& entity = *its;
        m_shown.push_back(&entity);
        entity.place.put_at({0, 0, 0});
        entity.was_placed = true;
        entity.show(true);
        dress(entity, each);
        if (auto* const plays = dynamic_cast<CAnimationComponent*>(entity.way(Way::kAnimation))) {
            plays->use_tree(kTree);
            plays->play(each.m_action, -1, 3);
            plays->step(1.0f / 30);
        }
    }
    look_at(scene);
}

void CreditsScenes::step(int32_t number, float delta, bool stick_counts) {
    if (number < 0 || number >= count()) return;
    const Scene& scene = m_scenes[static_cast<size_t>(number)];
    const PadDevice* const pad = stick_counts && g_input_devices ? &g_input_devices->m_pad : nullptr;
    const float aside = pad ? pad->value(kInputStickX) : 0, up = pad ? pad->value(kInputStickY) : 0;
    const Matrix wanted = product(turn_about(scene.m_right, scene.m_most_up * up), turn_about(scene.m_up, -(aside * scene.m_most_aside)));
    if (!is_like(m_turned, wanted)) m_turned = turned_between(m_turned, wanted, delta * 30 * (1.0f / 60));
    for (CEntity* const each : m_shown) {
        each->place.take_matrix(m_turned);
        each->step(game_entities(), delta);
    }
}

void CreditsScenes::drop_actors() {
    for (const auto& [name, entity] : m_made) game_entities().delete_later(*entity);
    m_made.clear();
}

}  // namespace msr::game
