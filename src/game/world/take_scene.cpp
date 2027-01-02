// The scene of a take: its actors play, those that they stand for aren't there meanwhile, and a file moves the camera. docs/cutscenes.md
#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/fades.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/camera_animation.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/scene.h"
#include "game/graphics/shared_effects.h"
#include "game/math/angles.h"
#include "game/math/matrix.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/attack_turns.h"
#include "game/world/audio_component.h"
#include "game/world/character_movement.h"
#include "game/world/cutscene.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/model_component.h"
#include "game/world/player_change.h"
#include "game/world/placed_sound.h"
#include "game/world/player_movement.h"
#include "game/world/scenario_entities.h"
#include "game/world/sound_there.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr const char* kBody = "FullBody";
constexpr float kFrame = 0x1.111112p-5f;             // a 30th

const StringId& name_of_samus() { static const StringId kSamus("Samus"); return kSamus; }
const StringId& name_of_ball() { static const StringId kBall("morphball"); return kBall; }

CModelUpdaterComponent* model_of(const CEntity& entity) { return static_cast<CModelUpdaterComponent*>(entity.way(Way::kModelUpdater)); }

// @ 0x001ED18C
bool is_seen(const CEntity& entity) {
    const CModelUpdaterComponent* const its = model_of(entity);
    return its && its->m_visible;
}

CAnimatedCameraCtrl* steered_by(const CCameraComponent& camera) {
    static const StringId kAnimated("ANIMATED");
    return dynamic_cast<CAnimatedCameraCtrl*>(camera.controller(kAnimated));
}

}  // namespace

CastMember::~CastMember() { delete m_entity; }

// FIX (A): without a main actor in an action the original reads through null.
bool Take::counts_as_played() const {
    if (m_can_be_skipped) return false;
    const TakeActor* const first = main();
    const CAnimationComponent* const animation = first && first->m_plays && first->m_plays->m_entity ? animation_of(*first->m_plays->m_entity) : nullptr;
    const Action* const action = animation ? animation->action_in(kBody) : nullptr;
    return !action || action->m04 != Action::kRepeats;
}

bool Take::someone_stands_for_player() const {
    return std::ranges::any_of(m_actors, [](const TakeActor& each) { return each.m_name == name_of_samus() || each.m_name == name_of_ball(); });
}

// Left out, as no take that is played needs it: that nothing of the level is seen (0x001D80A0), the scene's layers (0x0019B240, 0x0019B2E4) and its lights
// (0x00173844), and that the clock begins anew (0x001D08EC), which with ours has a step's length all the same. FIX (A): without a camera there is no scene.
void Take::begin() {
    m_is_over = m_went_to_its_end = false;
    if (m_is_under_way) return;
    CCameraComponent* const camera = game_camera(game_entities());
    CAnimatedCameraCtrl* const steers = camera ? steered_by(*camera) : nullptr;
    if (!steers || !main()) {
        m_is_over = true;
        return;
    }
    m_nearest = std::exchange(camera->m_nearest, 10.0f);
    m_farthest = std::exchange(camera->m_farthest, 50000.0f);
    camera->stop_shaking();
    lock_take_packs(m_pack, false);
    Scene& scene = *g_frame_drawing->m_scene;
    m_own_light_was_on = scene.own_light_is_on();
    scene.set_own_light(false);
    if (!m_keeps_slanted_view) m_slanted_view_before = std::exchange(g_drawer->m_slanted_view, -1.0f);
    m_is_under_way = true;
    m_time = 0;
    g_drawer->m_in_cutscene = true;
    shared_effects().end_all();
    for (const StringId& each : m_turned_on) turn_level_thing(each, true);

    steers->stop();
    const bool at_once = m_enter_factor < 0;
    script::Properties options;
    options.set(StringId("ManuallyControlled"), true);
    options.set(StringId("ExitInterpTime"), m_leave_time);
    options.set(StringId("ExitWantsToForceEntitiesInFOV"), true);
    options.set(StringId("InitInterpFactor"), m_enter_factor);
    options.set(StringId("InitInterpTime"), m_enter_time);
    options.set(StringId("RawChange"), at_once);
    options.set(StringId("AnimPosOffsetX"), m_at.x);
    options.set(StringId("AnimPosOffsetY"), m_at.y);
    options.set(StringId("AnimPosOffsetZ"), m_at.z);
    steers->take_file(options, m_camera_file);
    camera->play(*steers, at_once);
    if (*m_start_script.c_str()) script::call(m_start_script.c_str());
    attack_turns().choose();
    cast_comes();

    ScreenFade& fade = g_game->m_first_fade;
    constexpr float kBlack[3] = {};
    if (fade.m_is_out && !fade.m_fade_in_waits && !fade.m_rectangle->m_is_fading) fade.fade_in(0.1f, 0.5f, 0.25f, kBlack);
}

void Take::cast_comes() {
    for (TakeActor& each : m_actors)
        if (&each != main()) bind(each), cast_begins(each);
    bind(*main());
    cast_begins(*main());
    if (CEntity* const player = game_entities().m_player.get(); player && !someone_stands_for_player()) player->show(false);
    const auto start_over = [](const TakeActor& actor) {
        if (CAnimationComponent* const its = animation_of(*actor.m_plays->m_entity)) its->set_time_in(kBody, 0);
    };
    start_over(*main());
    for (const TakeActor& each : m_actors)
        if (&each != main()) start_over(each);
}

// Left out: a name that is worked out from a script's words (one that begins with a =).
void Take::bind(TakeActor& actor) {
    if (actor.m_name.empty() || actor.m_stands_for) return;
    if (actor.m_is_made) {                           // with 0x001F2000
        const CEntity* const point = game_entities().find(actor.m_name, EntityLists::kAsScripts);
        const auto* const makes = point ? dynamic_cast<const CSpawnPointComponent*>(point->part(StringId("SPAWNPOINT"))) : nullptr;
        if (makes) actor.m_stands_for = makes->m_last;
    } else if (actor.m_name == name_of_samus()) ask_for_samus(*g_game, true, true, StandsUp::kCrouched, StringId(), false);
    else if (actor.m_name == name_of_ball()) ask_for_ball(*g_game, true, true);
    if (!actor.m_is_made) actor.m_stands_for = EntityHandle(game_entities().find(actor.m_name, EntityLists::kAsScripts));
    CEntity* const its = actor.m_stands_for.get();
    if (!its || its->way(Way::kSamusMovement)) return;
    const auto switch_off = [its](Way which) {
        CComponent* const part = its->way(which);
        if (!part || !part->enabled()) return false;
        part->enable(false);
        return true;
    };
    actor.m_ai_is_off = switch_off(Way::kAI);
    actor.m_movement_is_off = switch_off(Way::kMovement);
}

void Take::cast_begins(TakeActor& actor) {
    CEntity& its = *actor.m_plays->m_entity;
    its.turn(true);
    its.show(false);
    its.put_at(m_at);
    if (const CModelUpdaterComponent* const model = model_of(its); model && model->m_held) {
        model->m_held->m_object.set_can_be_unseen(false);
        DrawnModel& drawn = *model->m_held->m_object.m_item;
        if (m_has_file_colors && drawn.model()->m_material_animations.empty()) drawn.take_file_colors();   // else they would no longer move
        if (m_has_file_colors) drawn.model()->animate_materials_again();
    }
    static const StringId kFirst("0");
    if (auto* const effects = static_cast<CFXComponent*>(its.way(Way::kFX)); effects && m_effects_begin_off && actor.m_action != kFirst) effects->enable_all(false, true);
    stop_sounds_of(its, true, false);
    pass_frames(actor, -1, 0);
    if (CAnimationComponent* const plays = animation_of(its)) {
        plays->play(actor.m_action);
        plays->hold(&actor != main());
    }
}

// No take has a list of frames at which it stands (event 166, 0x001D7C70). Left out: what the sub-areas are told of the next take as it ends (0x001C715C).
void Take::step(float delta) {
    TakeActor* const first = main();
    if (!m_is_under_way || !first) return;
    static const StringId kSpeed("Anim Speed"), kTimes("Speed Multiplier");
    CEntity& its = *first->m_plays->m_entity;
    CAnimationComponent* const plays = animation_of(its);
    const Action* const action = plays ? plays->action_in(kBody) : nullptr;
    if (!action) return;
    float speed = 1.0f;
    plays->tag_number(kSpeed, kTimes, &speed);
    const float passed = canonical(delta * speed);
    m_time = canonical(plays->m_back ? m_time - passed : m_time + passed);
    const int32_t before = plays->frame_in(kBody), now = frame_at(m_time);
    if (action->m04 != Action::kRepeats && now >= int32_t(action->frames)) {
        m_is_over = m_went_to_its_end = true;
        m_is_under_way = false;
        m_ear_share = -1.0f;
        return;
    }
    EntityLists& lists = game_entities();
    pass_frames(*first, before, now);
    if (delta > 0) step_other(*first, delta);
    its.step(lists, std::fabs(canonical(canonical(m_time - plays->seconds_in(kBody)) / speed)));
    const float at = plays->seconds_in(kBody);
    for (TakeActor& each : m_actors) {
        if (&each == first) continue;
        pass_frames(each, before, now);
        if (delta > 0) step_other(each, delta);
        CEntity& other = *each.m_plays->m_entity;
        if (CAnimationComponent* const theirs = animation_of(other)) theirs->set_time_in(kBody, at, true);
        other.step(lists, delta);
    }
    if (m_is_unseen) return;
    CCameraComponent* const camera = game_camera(lists);
    CAnimatedCameraCtrl* const steers = camera ? steered_by(*camera) : nullptr;
    if (!steers) return;
    steers->m_file_time = at;
    steers->m_since = canonical(steers->m_since + delta);
    camera->step(delta);
    const Vector3 &from = steers->m_now.position, &to = steers->m_target;
    g_ear = ear_between(from, to);
    place_sound_ear(g_ear, {g_ear.x + to.x - from.x, g_ear.y + to.y - from.y, g_ear.z + to.z - from.z});
    if (lists.m_scenario)
        for (CPositionalSoundComponent* const each : lists.m_scenario->m_placed_sounds) each->step(delta);   // 0x001D8048
}

// Left out: what its interpolation is told as it comes to be seen (0x001AD1F0), which only what stands in the level has.
void Take::pass_frames(TakeActor& actor, int32_t from, int32_t to) {
    if (from < actor.m_from && actor.m_from <= to) {
        if (CEntity* const other = actor.m_stands_for.get()) {
            if (is_seen(*other)) other->show(false);
            take_place(actor);
        }
        if (CEntity& its = *actor.m_plays->m_entity; !is_seen(its)) its.show(true);
    } else if (from < actor.m_until && actor.m_until < to) {
        hand_over(actor);
    }
}

// Whom it stands for goes on without being seen; its input is forgotten if it is.
void Take::step_other(TakeActor& actor, float delta) {
    CEntity* const other = actor.m_stands_for.get();
    if (!other) return;
    if (is_seen(*other)) {
        if (auto* const input = static_cast<CInputComponent*>(other->way(Way::kInput)); input && input->enabled()) input->forget_all();
        if (auto* const movement = static_cast<CPlayerMovement*>(other->way(Way::kPlayerMovement))) movement->input_ends();
        other->step(game_entities(), delta);
        return;
    }
    if (actor.m_is_over) {
        if (CAnimationComponent* const plays = animation_of(*other)) plays->step(delta);
    } else {
        other->steps_taken = 1;
    }
    if (CModelUpdaterComponent* const model = model_of(*other)) model->step(delta);
}

// The place is that from which its joint, in what it does afterwards, is where the actor's is at the end.
// Left out, of the effects: a time and a material of its model (0x00202C54, 0x00202CB8).
void Take::take_place(TakeActor& actor) {
    CEntity& other = *actor.m_stands_for.get();
    CAnimationComponent *const plays = animation_of(other), *const actors = animation_of(*actor.m_plays->m_entity);
    if (!plays || actor.m_after.empty() || actor.m_joint.empty()) return;
    Matrix joint = scale_matrix(1, 1, 1), at_end = joint;
    if (!has_action(other, actor.m_after.c_str()) ||
        !plays->joint_in(canonical(static_cast<float>(actor.m_after_frame) * kFrame), plays->find_for_joint(actor.m_after, actor.m_joint), actor.m_joint, &joint, false))
        return;
    if (!actors) return;
    static const StringId kFullBody(kBody);
    const Action* const action = actors->find_action(kFullBody, actor.m_action, false);
    if (!action) return;                             // FIX (A): the original reads through null
    const float frames = static_cast<float>(actor.m_until >= 0 ? actor.m_until + 1 : int32_t(action->frames));
    if (!actors->joint_in(canonical(frames * kFrame), actors->find_for_joint(action->name, actor.m_joint), actor.m_joint, &at_end)) return;

    if (other.way(Way::kAI) && action_has(other, "Can Blend to Relax")) plays->play(plays->m_default, -1.0f, kOnlyAfter);   // 0x00202B38
    auto* const movement = static_cast<CMovementComponent*>(other.way(Way::kMovement));
    if (movement) movement->stop(false);
    if (auto* const attacks = dynamic_cast<CAttackComponent*>(other.way(Way::kAttack))) attacks->begins(), attacks->ends();   // 0x00203D58
    if (auto* const effects = static_cast<CFXComponent*>(other.way(Way::kFX))) effects->end_hurt(), effects->end_struck();
    plays->play(actor.m_after, 0, kAgain, actor.m_after_frame);
    const Matrix to = product(at_end, inverse(joint));
    const Vector3 place{to.rows[0][3], to.rows[1][3], to.rows[2][3]};
    if (auto* const character = dynamic_cast<CCharacterMovement*>(movement)) character->stand_at(place);
    else other.put_at(place);
    plays->play(actor.m_after, 0, kOnlyAfter, actor.m_after_frame);

    const Vector3 ahead = msr::turned(turn_by(angles_of(to)), {0, 0, 1});
    const float by = canonical(1.0f / canonical(canonical(std::sqrt(ahead.x * ahead.x + ahead.y * ahead.y + ahead.z * ahead.z)) + 0x1.a36e2ep-14f));   // 0.0001
    const Vector3 way{canonical(ahead.x * by), canonical(ahead.y * by), canonical(ahead.z * by)};
    other.face(within_half_turn(Vector3{0, crt::f32_atan2(way.x, way.z), 0}));
    if (movement) {
        constexpr float kNot = 0;
        movement->stop(false);
        movement->ask_for(&way, &way, &kNot);
    }
    if (auto* const finds = dynamic_cast<CAINavigationComponent*>(other.way(Way::kAINavigation))) finds->order({.look = way, .kind = NavigationOrder::Kind::kNone}, false);
    if (CModelUpdaterComponent* const model = model_of(other)) {
        model->step(0);
        if (model->m_held) model->m_held->step_at_once(0, true);
    }
    plays->hold(true);
}

void Take::hand_over(TakeActor& actor) {
    if (actor.m_is_over) return;
    actor.m_plays->m_entity->show(false);
    if (CEntity* const other = actor.m_stands_for.get()) {
        if (CAnimationComponent* const plays = animation_of(*other)) plays->hold(false);
        if (auto* const effects = static_cast<CFXComponent*>(other->way(Way::kFX))) effects->end_hurt();
        if (auto* const movement = static_cast<CPlayerMovement*>(other->way(Way::kPlayerMovement))) movement->input_begins();
        other->show(actor.m_other_is_seen);
    }
    actor.m_until = -1;
    actor.m_is_over = true;
}

Vector3 Take::ear_between(const Vector3& from, const Vector3& to) {
    const auto less = [](const Vector3& a, const Vector3& b) { return Vector3{canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; };
    const auto square = [](const Vector3& v) { return canonical(v.x * v.x + v.y * v.y + v.z * v.z); };
    const auto along = [&from](const Vector3& way, float far) {
        return Vector3{canonical(from.x + canonical(way.x * far)), canonical(from.y + canonical(way.y * far)), canonical(from.z + canonical(way.z * far))};
    };
    const Vector3 whole = less(to, from);
    const float one = canonical(1.0f / canonical(std::sqrt(square(whole))));
    const Vector3 ahead{canonical(whole.x * one), canonical(whole.y * one), canonical(whole.z * one)};
    if (!std::exchange(m_ear_is_placed, true)) {
        m_ear_share = canonical(1.0f - canonical(m_ear_before_target * one));
        if (1.0f < m_ear_share) m_ear_share = 1.0f;
    }
    Vector3 ear = along(whole, m_ear_share);
    if (m_ear_nearest >= 0 && canonical(m_ear_nearest * m_ear_nearest) > square(less(to, ear))) ear = along(ahead, m_ear_nearest);
    if (m_ear_farthest >= 0 && canonical(m_ear_farthest * m_ear_farthest) < square(less(to, ear))) ear = along(ahead, m_ear_farthest);
    return ear;
}

void Take::actor_ends(TakeActor& actor) {
    if (m_went_to_its_end) hand_over(actor);
    if (!actor.m_plays) return;
    CEntity& its = *actor.m_plays->m_entity;
    stop_sounds_of(its, *m_next.c_str() != 0, false);   // all, when no other take follows
    its.turn(false);
    if (CAnimationComponent* const plays = animation_of(its)) plays->stop_all();
    CEntity* const other = actor.m_stands_for.get();
    if (!other) return;
    if (std::exchange(actor.m_ai_is_off, false))
        if (CComponent* const part = other->way(Way::kAI)) part->enable(true);
    if (std::exchange(actor.m_movement_is_off, false))
        if (CComponent* const part = other->way(Way::kMovement)) part->enable(true);
}

// The take runs to its end at once. Of what its actors set off, what is sure to come and what comes at an action's end are left out by the original itself; anything else comes.
bool Take::skip() {
    if (!m_can_be_skipped || !main()) return false;
    if (*m_skip_script.c_str()) script::call(m_skip_script.c_str());
    run_to_end(false);
    choose_look(look_of_sub_area(), false, true);
    return m_is_over;
}

void Take::run_to_end(bool tells_all) {
    const TakeActor* const first = main();
    if (!first) return;
    constexpr uint32_t kUntold = 1u << uint32_t(ActionMoment::kSureEvent) | 1u << uint32_t(ActionMoment::kEnded);
    const auto each_tree = [this](auto what) {
        for (const TakeActor& each : m_actors)
            if (const CAnimationComponent* const plays = animation_of(*each.m_plays->m_entity); plays && plays->m_tree) what(plays->m_tree->m100);
    };
    if (!tells_all) each_tree([](uint32_t& told) { told &= ~kUntold; });
    const CAnimationComponent* const plays = animation_of(*first->m_plays->m_entity);
    if (const Action* const action = plays ? plays->action_in(kBody) : nullptr) {
        step(canonical(canonical(canonical(static_cast<float>(action->frames) * kFrame) - kFrame) - plays->seconds_in(kBody)));
        step(0x1.555556p-2f);                        // a third
    }
    if (!tells_all) each_tree([](uint32_t& told) { told |= kUntold; });
}

void Take::pass() {
    m_is_over = m_went_to_its_end = false;
    m_is_under_way = m_is_unseen = true;
    m_time = 0;
    attack_turns().choose();
    cast_comes();
    if (!m_can_be_skipped || !skip()) run_to_end(true);
    m_is_under_way = false;
    cast_goes();
}

void Take::show_actor(const String& like, bool seen, bool animates_again) {
    const auto is_meant = [&like](const TakeActor& each) {
        const std::string_view name = each.m_plays ? each.m_plays->m_entity->name.c_str() : "";
        const size_t found = name.find(like.c_str());
        return found != name.npos && found < std::min(name.find('_'), name.size());
    };
    const TakeActor* meant = nullptr;
    for (const TakeActor& each : m_actors)
        if (!meant && &each != main() && is_meant(each)) meant = &each;
    if (!meant && main() && is_meant(*main())) meant = main();
    if (!meant) return;
    const CEntity& its = *meant->m_plays->m_entity;
    if (CModelUpdaterComponent* const model = model_of(its); model && model->m_held) {
        model->set_visible(seen);
        if (animates_again) animate_materials_again(its);
    }
    if (CComponent* const effects = its.way(Way::kFX)) effects->set_visible(seen);
}

// Left out: the ear goes to 0, 0, 0 after a take with "cutscenes/cs" in its name (+0x1D4, 0x0017621C), which no take of the cartridge has.
void Take::end() {
    m_is_over = true;
    m_is_under_way = false;
    for (const StringId& each : m_turned_on) turn_level_thing(each, false);
    lock_take_packs(m_pack, true);
    g_frame_drawing->m_scene->set_own_light(m_own_light_was_on);
    if (!m_keeps_slanted_view) g_drawer->m_slanted_view = m_slanted_view_before;
    g_drawer->m_in_cutscene = false;
    if (CCameraComponent* const camera = game_camera(game_entities())) {
        if (CAnimatedCameraCtrl* const steers = steered_by(*camera); steers && !*m_next.c_str()) {
            steers->stop();
            steers->take_file({}, StringId(""));
        }
        camera->m_nearest = m_nearest;
        camera->m_farthest = m_farthest;
        camera->ease_all();
        camera->look_again(std::bit_cast<uint32_t>(m_leave_time) >= 0xBF7FFFFE);   // -1 and less, and what is no number
        camera->step(0);
    }
    cast_goes();
}

void Take::cast_goes() {
    for (TakeActor& each : m_actors)
        if (&each != main()) actor_ends(each);
    if (TakeActor* const first = main()) actor_ends(*first);
    if (CEntity* const player = game_entities().m_player.get(); player && m_went_to_its_end && !someone_stands_for_player()) player->show(true);
    for (TakeActor& each : m_actors) each.m_is_over = false;
}

}  // namespace msr::game
