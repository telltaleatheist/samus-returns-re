#include "game/camera/camera_component.h"

#include <algorithm>
#include <list>
#include <string>

#include "crt/arm_float.h"
#include "game/camera/animated_camera.h"
#include "game/camera/boss_camera.h"
#include "game/camera/camera_fx.h"
#include "game/camera/death_camera.h"
#include "game/camera/diggernaut_camera.h"
#include "game/camera/dna_camera.h"
#include "game/camera/melee_camera.h"
#include "game/camera/metroid_camera.h"
#include "game/camera/queen_camera.h"
#include "game/camera/ridley_camera.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/reflection/declare.h"
#include "game/script/arguments.h"
#include "game/world/cutscene.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/scenario.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr int32_t kWorld = 0;       // the scene's pass
constexpr int32_t kFirst = 5000;    // its parts step before those of other orders

// What each controller's constructor sets of what all have. What else its class has and does isn't ported, but
// for one with a class of its own here: it steps as any controller does.
struct Kind {
    StringId name;
    int32_t rank = 0;
    bool yields = false;
    CCameraCtrl::Pace pace = CCameraCtrl::kByTime;
    float round = 0;
    float interp = -1.0f;
    CCameraCtrl* (*make)() = [] { return new CCameraCtrl; };
};
const Kind& kind(size_t i) {
    using enum CCameraCtrl::Pace;
    constexpr float kRound = 0x1.333334p-3f;
    static const Kind kKinds[] = {
        {StringId("METROID"), 1, false, kByTime, 0, -1.0f, [] () -> CCameraCtrl* { return new CMetroidCameraCtrl; }},   // @ 0x0033737C
        {StringId("PUREFOLLOW")},                                        // @ 0x0039C6BC
        {StringId("ADN"), 3, true, kInRounds, 0, 1000.0f, [] () -> CCameraCtrl* { return new CADNCameraCtrl; }},   // @ 0x002B3524
        {StringId("FREECAMERA"), 6, false, kByTime, kRound},             // @ 0x002D5B78
        {StringId("ANIMATED"), 5, false, kByTime, kRound, -1.0f, [] () -> CCameraCtrl* { return new CAnimatedCameraCtrl; }},   // @ 0x00350F58
        {StringId("RIDLEYPRESETCHANGE"), 3, true, kInRounds, 0, 1.0f, [] () -> CCameraCtrl* { return new CRidleyPresetChangeCameraCtrl; }},   // @ 0x00421EDC
        {StringId("SYNCRONIZEDBLOCK"), 3, true, kInRounds, 0, 1000.0f, [] () -> CCameraCtrl* { return new CSynchronizedBlockCameraCtrl; }},   // @ 0x0041BC20
        {StringId("MELEE"), 3, true, kInRounds, 0, 1000.0f, [] () -> CCameraCtrl* { return new CMeleeCameraCtrl; }},   // @ 0x002F4010
        {StringId("MANICMINERBOTSTUN"), 3, true, kByTime, 0, 20.0f, [] () -> CCameraCtrl* { return new CManicMinerBotStunCameraCtrl; }},   // @ 0x0041A810
        {StringId("QUEENGRAPPLE"), 3, true, kByTime, 0, 5.0f, [] () -> CCameraCtrl* { return new CQueenGrappleCameraCtrl; }},   // @ 0x003B9F70
        {StringId("BOSS"), 2, false, kByTime, 0, -1.0f, [] () -> CCameraCtrl* { return new CBossCameraCtrl; }},   // @ 0x002D473C
        {StringId("death"), 100, false, kByTime, kRound, -1.0f, [] () -> CCameraCtrl* { return new CDeathCameraCtrl; }},   // @ 0x002EECB4
    };
    static_assert(std::size(kKinds) == 12);
    return kKinds[i];
}

void insert(List<CCameraCtrl*>& list, uint32_t index, CCameraCtrl* added) {
    list.append(added);
    std::rotate(list.begin() + index, list.end() - 1, list.end());
}

}  // namespace

constinit CClass CCameraComponent::s_class = a_class<CCameraComponent, CComponent>("CCameraComponent");

// @ 0x002E9FE4
void CCameraComponent::declare(Declare<CCameraComponent>& d) {
    using C = CCameraComponent;
    d.property<&C::m_default_interp>("m_fDefaultInterp", 10.0f);
    d.read_only<&C::current_interp>("m_fCurrentInterp");
    d.property<&C::m_interp_change>("m_fCurrentInterpChangeSpeed", -1.0f);
    d.property<&C::m_nearest>("m_fDefaultNear", 100.0f);
    d.property<&C::m_farthest>("m_fDefaultFar", 60000.0f);
    d.function<&C::show_by_name>("SetLogicCameraParams");
    d.function<&C::controller_of>("GetLogicCameraController");
    d.read_only<&C::position>("vCurrentPos");
    d.read_only<&C::direction>("vCurrentDir");
}

CCameraComponent::~CCameraComponent() {
    if (CCameraCtrl* const playing = first()) playing->end();
    for (CCameraCtrl* const each : m_controllers) delete each;
    if (!m_camera) return;
    if (sees_through(m_camera, kWorld)) show_through(nullptr, kWorld);
    delete_object(m_camera, kWorld);
}

void CCameraComponent::start_camera(float field, float nearest, float farthest, const Vector3& position, const Vector3& direction) {
    m_camera = new CameraObject;
    m_camera->m_object.m_view->make_matrices();
    put_in_pass(m_camera->m_marks, m_camera->m_object, kWorld);
    m_camera->m_object.look_back(position, field, farthest);
    m_camera->m_object.look_along(direction);
    m_field = m_first_field = field;
    m_roll = 0;
    m_nearest = m_first_nearest = nearest;
    m_farthest = m_first_farthest = farthest;
    show_through(m_camera, kWorld);
    // Left out: the free camera's constructor sets "CompositeLights" of the renderer (0x001741D0).
    for (size_t i = 0; i < 12; ++i) {
        const Kind& of = kind(i);
        CCameraCtrl* const made = of.make();
        made->m_rank = of.rank;
        made->m_yields = of.yields;
        made->m_pace = of.pace;
        made->m_round = of.round;
        made->m_own_interp = made->m_interp = of.interp;
        made->set_up(*this, of.name, position, direction);
        m_controllers.append(made);
    }
}

void CCameraComponent::see_from(float nearest) {
    m_kept_nearest = g_cutscenes.plays() ? g_cutscenes.take().m_nearest : m_nearest;
    m_nearest = nearest;
}

CCameraCtrl* CCameraComponent::controller(const StringId& name) const {
    if (name.empty()) return nullptr;
    const auto found = std::ranges::find(m_controllers, name, &CCameraCtrl::m_name);
    return found == m_controllers.end() ? nullptr : *found;
}

CCameraCtrl* CCameraComponent::next() const {
    for (uint32_t i = 1; i < m_at_play.size(); ++i)
        if (CCameraCtrl* const one = *(m_at_play.begin() + i); !one->is_over()) return one;
    return nullptr;
}

// One that is over once it has looked hands on to the next that isn't. The original can be told to ease, too; no caller does.
void CCameraComponent::look_again(bool at_once) const {
    for (CCameraCtrl* one = first(); one;) {
        one->aim(0, true);
        CCameraCtrl* const then = one->is_over() ? next() : one;
        if (then == one) return void(one->m_eases = !at_once);
        one = then;
    }
}

void CCameraComponent::ease_all() const {
    for (CCameraCtrl* const each : m_controllers) each->m_eases = true;
}

void CCameraComponent::play(const StringId& name, bool at_once) {
    if (CCameraCtrl* const wanted = controller(name)) play(*wanted, at_once);
}

void CCameraComponent::play(CCameraCtrl& wanted, bool at_once) {
    if (!wanted.m_enabled) return;
    if (wanted.get_class() == &CCameraCtrl::s_class) log_once(std::string("Not ported yet: how the camera's controller moves it: ") + wanted.m_name.c_str());
    ease_all();
    if (first() == &wanted) {
        if (!at_once) {
            if (wanted.m_camera) wanted.stand_as(*wanted.m_camera);
        } else {
            wanted.jump();
            wanted.place_camera(false);
        }
        return;
    }
    wanted.m_eases = !at_once;
    if (std::ranges::find(m_at_play, &wanted) != m_at_play.end()) {
        wanted.went();
        m_at_play.remove(&wanted);
    }
    const auto before = std::ranges::find_if(m_at_play, [&](const CCameraCtrl* each) { return each->m_rank <= wanted.m_rank; });
    if (!m_at_play.empty() && before != m_at_play.begin()) {
        wanted.came();
        insert(m_at_play, uint32_t(before - m_at_play.begin()), &wanted);
        return;
    }
    CCameraCtrl* const other = first();
    if (!other) {
        insert(m_at_play, 0, &wanted);
        wanted.begin(*m_camera);
        wanted.came();
        return;
    }
    other->end();
    wanted.came();
    insert(m_at_play, 0, &wanted);
    wanted.begin(*m_camera);
    if (other->m_yields) {
        other->went();
        m_at_play.remove(other);
    }
}

void CCameraComponent::show(CLogicCamera& camera, bool at_once, bool takes_interp, bool plays) {
    CCameraCtrl* const wanted = controller(camera.controller);
    if (camera.is_static && wanted) {
        wanted->want_position(camera.position);
        wanted->want_direction(camera.direction);
    }
    m_field = camera.fov_x;
    if (takes_interp) m_default_interp = camera.default_interpolation;
    if (wanted) wanted->m_level_camera = ObjectRef(&camera);
    static const StringId kAnimated("ANIMATED");
    const CCameraCtrl* const playing = first();
    if (plays && (!playing || playing->m_name != camera.controller || playing->m_name == kAnimated || !playing->m_enabled)) play(camera.controller, at_once);
}

void CCameraComponent::shake(CCameraFX& preset) {
    if (std::ranges::find(m_shakes, &preset) == m_shakes.end()) m_shakes.append(&preset);
    else preset.forget_direction();
    preset.start();
}

bool CCameraComponent::is_shaken_by(const CCameraFX& preset) const { return std::ranges::find(m_shakes, &preset) != m_shakes.end(); }

void CCameraComponent::stop_shake(CCameraFX& preset) {
    m_shakes.remove(&preset);
    preset.forget_direction();
}

void CCameraComponent::stop_shaking() {
    for (CCameraFX* const each : m_shakes) each->forget_direction();
    m_shakes.clear();
}

void CCameraComponent::play_melee(CEntity& who, const Vector3& way, float seconds, float least_distance) {
    static const StringId kMelee("MELEE"), kCurve("diss");
    if (dynamic_cast<CMeleeCameraCtrl*>(first())) {
        first()->end();
        m_at_play.remove_at(0);
        if (CCameraCtrl* const next = first(); next && !next->is_over()) next->begin(*m_camera);
    }
    auto* const melee = dynamic_cast<CMeleeCameraCtrl*>(controller(kMelee));
    if (!melee) return;
    melee->m_other = EntityHandle(&who);
    melee->m_time_left = seconds;
    melee->m_ahead = melee->m_behind = {100.0f, 50.0f};
    melee->m_least_distance = least_distance;
    melee->m_shake = kMelee, melee->m_shakes_along = way;
    melee->m_slow_for = 0x1.51eb86p-2f;      // 0.33
    melee->m_slow_speed = 0x1.47ae14p-7f;    // 0.01
    melee->m_slow_curve = kCurve;
    play(*melee, false);
}

void CCameraComponent::play_file(const script::Properties& options, const StringId& file, CEntity* around, const CameraCalls& calls) {
    static const StringId kAnimated("ANIMATED"), kReplaces("ReplaceCurrentCameraAnimation"), kRaw("RawChange"), kNextMoves("UpdateGoalParamsOnExitInterpolation"),
        kLoops("LoopAnim"), kTimeOfOther("UseRelativeAnimTime");
    auto* const animated = dynamic_cast<CAnimatedCameraCtrl*>(controller(kAnimated));
    if (!animated || (animated->m_has_camera && !options.get(kReplaces, true))) return;
    animated->take_file(options, file, around, calls);
    animated->m_next_moves = options.get(kNextMoves, false);
    animated->m_loops = options.get(kLoops, false);
    animated->m_time_of_other = options.get(kTimeOfOther, false);
    play(*animated, options.get(kRaw, false));
}

void CCameraComponent::stop_file() const {
    static const StringId kAnimated("ANIMATED");
    if (auto* const animated = dynamic_cast<CAnimatedCameraCtrl*>(controller(kAnimated))) animated->stop();
}

void CCameraComponent::look_as_at_first() const {
    if (!m_camera) return;
    m_camera->m_object.m_view->look_back(m_first_field, m_first_nearest, m_first_farthest);
    m_camera->m_object.m_refilled = true;
}

void CCameraComponent::put_at(const Vector3& position) {
    if (CCameraCtrl* const playing = first()) playing->m_now.position = position, playing->want_position(position);
}

void CCameraComponent::turn_to(const Vector3& direction) {
    if (CCameraCtrl* const playing = first()) playing->m_now.direction = direction, playing->want_direction(direction);
}

void CCameraComponent::wait_for(CCameraCtrl& wanted, float interp, float change, float seconds) {
    if (m_waits_for && m_waits_for != &wanted) m_waits_for->m_interp = m_waits_for->m_own_interp;
    m_waits_for = &wanted;
    m_wait = seconds;
    wanted.m_interp = interp;
    if (change < 0) m_current_interp = interp;
    m_interp_change = change;
}

void CCameraComponent::wait_on(CCameraCtrl& wanted, float interp, float change, float delta) {
    const float left = canonical(m_wait - delta);
    m_wait = left < -1.0f ? -1.0f : left;
    if (m_wait > 0 || m_waits_for != &wanted) return;
    m_wait = -1.0f;
    wanted.m_interp = interp;
    m_interp_change = change;
}

bool CCameraComponent::ear(Vector3* at, Vector3* looks_at) const {
    const CCameraCtrl* const its = first();
    const CCameraCtrl::Ear where = its ? its->ear() : CCameraCtrl::Ear::kNearPlayer;
    if (where != CCameraCtrl::Ear::kAtCamera && where != CCameraCtrl::Ear::kAtTarget) return false;
    const auto& [place, way, field, roll, depth] = its->m_now;
    const Vector3 target{canonical(place.x + way.x * depth), canonical(place.y + way.y * depth), canonical(place.z + way.z * depth)};
    const bool there = where == CCameraCtrl::Ear::kAtTarget;
    *at = there ? target : place;
    *looks_at = there ? Vector3{canonical(target.x + way.x), canonical(target.y + way.y), canonical(target.z + way.z)} : target;
    return true;
}

Vector3 CCameraComponent::position() const { return first() ? first()->m_now.position : Vector3{0, 0, 0}; }
Vector3 CCameraComponent::direction() const { return first() ? first()->m_now.direction : Vector3{0, 0, 0}; }

void CCameraComponent::show_by_name(const char* name, bool at_once) {
    if (CLogicCamera* const camera = find_level_camera(game_entities(), StringId(name))) show(*camera, at_once, true, true);
}

const char* CCameraComponent::controller_of(const char* name) {
    const CLogicCamera* const camera = find_level_camera(game_entities(), StringId(name));
    return camera ? camera->controller.c_str() : nullptr;
}

CCameraCtrl* CCameraComponent::drop_finished() {
    CCameraCtrl* playing = nullptr;
    bool one_ended = false;
    while (!m_at_play.empty()) {
        playing = m_at_play[0];
        if (!playing->is_over()) {
            if (one_ended) playing->begin(*m_camera);
            break;
        }
        if (!one_ended) playing->end();
        one_ended = true;
        playing->went();
        m_at_play.remove_at(0);
    }
    return playing;
}

void CCameraComponent::drop_all() {
    while (!m_at_play.empty()) {
        CCameraCtrl* const one = m_at_play[0];
        one->end();
        one->went();
        m_at_play.remove_at(0);
    }
}

// Each controller is told too (its vtable +0x30), and none does anything then.
void CCameraComponent::forget_level() {
    stop_shaking();
    m_region = nullptr;
}

void CCameraComponent::take_away(const CClass& kind) {
    for (uint32_t i = 0; i < m_at_play.size();) {
        if (m_at_play[i]->get_class() != &kind) {
            ++i;
            continue;
        }
        if (i == 0) m_at_play[0]->end();
        m_at_play.remove_at(i);
        if (CCameraCtrl* const next = i == 0 ? first() : nullptr; next && !next->is_over()) next->begin(*m_camera);
    }
}

void CCameraComponent::step(float delta) {
    static const StringId kRidley("RIDLEYPRESETCHANGE"), kFree("FREECAMERA");
    if (!enabled()) return;
    if (first() && first()->m_name == kRidley) delta = canonical(delta / game_speed());
    if (m_on_for > 0) {
        m_on_for = canonical(m_on_for - delta);
        if (m_on_for <= 0) return enable(false);
    }
    if (m_ignores_slow_motion) delta = canonical(delta / game_speed());
    if (!m_camera) return;
    if (m_is_free) play(kFree, false);

    CCameraCtrl* const playing = drop_finished();
    if (!playing) return;                                // the last one that ended still steps once

    m_other_interp_for = canonical(m_other_interp_for - delta);
    float wanted = playing->m_interp;
    if (!(wanted > 0)) {
        if (m_other_interp_for > 0)
            wanted = m_other_interp;
        else
            m_other_interp_for = 0, wanted = m_default_interp;
    }
    if (!(m_interp_change >= 0)) {
        m_current_interp = wanted;
    } else {
        float share = canonical(m_interp_change * delta);
        share = share <= 0 ? 0 : share >= 1.0f ? 1.0f : share;
        m_current_interp = canonical(m_current_interp + canonical(wanted - m_current_interp) * share);
    }
    playing->step(delta);
    CameraStand stand = playing->m_now;
    for (uint32_t i = 0; i < m_shakes.size();) {
        CCameraFX* const each = m_shakes[i];
        each->step(delta, stand);
        if (each->over()) m_shakes.remove_at(i), each->forget_direction();
        else ++i;
    }
    CameraView& view = *m_camera->m_object.m_view;
    if (view.m_is_carried) return;
    m_camera->m_object.look_back(stand.position, stand.field, m_farthest);
    m_camera->m_object.look_along(stand.direction);
    view.m_roll = stand.roll;
    view.set_m44(stand.depth > 1.0f ? stand.depth : 1.0f);
    m_camera->m_object.m_refilled = true;
}

void make_camera_entity(EntityLists& lists, const char* name) {
    if (lists.find(StringId(name), EntityLists::kAsScripts)) return;
    auto* const entity = new CEntity;                    // @ 0x001A4C24
    entity->name = StringId(lists.free_name(name).c_str());
    lists.m_waiting.push_back(entity);
    entity->steps_with_enemies = true;
    struct Row {
        const char* name;
        const char* component;
        float interval;
    };
    for (const Row& row : {Row{"CAMERA", "CCameraComponent", 0.0f}, Row{"SCRIPT", "CScriptComponent", -1.0f}}) {
        std::unique_ptr<CComponent> part = make_component(StringId(row.component));
        if (!part) continue;
        auto* const settings = new CCharClassComponent;
        settings->name = StringId(row.name);
        settings->component = StringId(row.component);
        settings->interval = row.interval;
        settings->m14 = kFirst;
        part->take_settings(settings, true);
        entity->add(std::move(part));
    }
    entity->sort_parts();
    entity->start_parts();
    entity->waits_for_group = false;
    entity->turn(true);
    auto* const camera = static_cast<CCameraComponent*>(entity->way(Way::kCamera));
    if (!camera) return;
    camera->start_camera(45.0f, 100.0f, 15000.0f, {0, 0, 15000.0f}, {0, 0, -1.0f});
    if (CEntity* const player = lists.m_player.get()) {   // nothing comes of it, as no controller is at play yet
        const Matrix& at = player->place.m_matrix;
        camera->put_at({canonical(at.rows[0][3] + 0.0f), canonical(at.rows[1][3] + 0.0f), canonical(at.rows[2][3] + 2000.0f)});
        camera->turn_to({0, 0, -1.0f});
    }
}

CCameraComponent* game_camera(EntityLists& lists) {
    CEntity* const entity = lists.camera();
    return entity ? static_cast<CCameraComponent*>(entity->way(Way::kCamera)) : nullptr;
}

namespace {
std::list<CLogicCamera> script_cameras;   // each stays where it is, as controllers point to it
}

CLogicCamera& make_script_camera(const StringId& name) {
    delete_script_camera(name);
    CLogicCamera& made = script_cameras.emplace_front();
    made.name = name;
    return made;
}

void delete_script_camera(const StringId& name) {
    std::erase_if(script_cameras, [&](const CLogicCamera& its) { return its.name == name; });
}

CLogicCamera* find_level_camera(EntityLists& lists, const StringId& name) {
    const auto in = [&](auto& cameras) -> CLogicCamera* {
        const auto found = std::ranges::find(cameras, name, &CLogicCamera::name);
        return found == cameras.end() ? nullptr : &*found;
    };
    auto* const scenario = static_cast<Scenario*>(lists.m_scenario);   // the original has one class for both
    CLogicCamera* const its = scenario ? in(scenario->m_cameras) : nullptr;
    return its ? its : in(script_cameras);
}

}  // namespace msr::game
