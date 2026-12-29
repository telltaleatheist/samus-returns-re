#include "game/world/diggernaut_chase.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/base/named_values.h"
#include "game/camera/camera_component.h"
#include "game/camera/metroid_camera.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/shared_effects.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/metroid_tunables.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_music.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/player_life.h"
#include "game/world/scenario.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassManicMinerBotHiddenMovement::s_class = a_class<CCharClassManicMinerBotHiddenMovement, CCharClassMovementComponent>("CCharClassManicMinerBotHiddenMovement");
constinit CClass CManicMinerBotHiddenMovement::s_class = a_class<CManicMinerBotHiddenMovement, CMovementComponent>("CManicMinerBotHiddenMovement");

namespace {

constexpr float kDiesFade = 0.6f, kSafeFade = 2.0f;  // seconds

struct Stage {                                       // @ 0x00731594
    const char *landmark, *start_point, *path, *action;
    float side;                                      // to which it goes
};
constexpr Stage kStage[CManicMinerBotHiddenMovement::kStages] = {
    {"LM_Stage1Start", "ST_ManicMinerBot_Stage1", "path1", "walkright", 1},
    {"LM_Stage2Start", "ST_ManicMinerBot_Stage2", "path2", "walkleft", -1},
    {"LM_Stage3Start", "ST_ManicMinerBot_Stage3", "path3", "walkright", 1},
};

const StringId& stage_kept() {                       // *0x007313D4
    static const StringId kName("ManicMinerBotChaseStageIdx");
    return kName;
}

const CEntity* player() { return game_entities().m_player.get(); }
bool is_player_dead() {
    const CEntity* const its = player();
    const auto* const life = its ? static_cast<const CLifeComponent*>(its->way(Way::kPlayerLife)) : nullptr;
    return life && life->is_dead();
}

CMetroidCameraCtrl* following_camera() {
    static const StringId kMetroid("METROID");
    const CCameraComponent* const camera = game_camera(game_entities());
    return camera ? dynamic_cast<CMetroidCameraCtrl*>(camera->controller(kMetroid)) : nullptr;
}

}  // namespace

void CManicMinerBotHiddenMovement::declare(Declare<CManicMinerBotHiddenMovement>& d) {
    using C = CManicMinerBotHiddenMovement;
    d.field<&C::m_stage>("m_iCurrentStageIdx", int32_t{kNoStage});
    d.told<static_cast<void (C::*)(MemoryStream&)>(&C::start_stage)>("StartStage", "fb");
    d.function<&C::player_is_dead>("OnPlayerDead");
    d.function<&C::player_is_safe>("OnPlayerReachedSafePoint");
}

CManicMinerBotHiddenMovement::~CManicMinerBotHiddenMovement() { let_go(); }

float CManicMinerBotHiddenMovement::path_seconds(float seconds) const { return own_seconds(animation_of(*entity)->m_tree, *m_path, m_at, seconds); }

Vector3 CManicMinerBotHiddenMovement::path_way(float seconds) const {
    const Matrix moved = animation_of(*entity)->motion(m_at, seconds, m_path, true, true, kMotionPlace);
    return {moved.rows[0][3], moved.rows[1][3], moved.rows[2][3]};
}

bool CManicMinerBotHiddenMovement::touches(const Collider& its, uint32_t layers, TouchListener& told) const {
    return g_level_shapes && g_level_shapes->m_space.test_shape(layers, *its.m_shape, its.m_place, &told);
}

void CManicMinerBotHiddenMovement::emit(HeldEffect& effect, bool on) { let_emit(effect, on); }
void CManicMinerBotHiddenMovement::ask_music(sound::MusicState state, float in) { ask_for_music(state, false, in); }
bool CManicMinerBotHiddenMovement::music_fights() const { return is_music_of(sound::MusicState::kCombat); }
void CManicMinerBotHiddenMovement::tell_level(int32_t stage, bool alive) { script::call("CurrentScenario.OnManicMinerBotHiddenStageFinished", {stage, alive}); }

void CManicMinerBotHiddenMovement::hide_impacts() {
    for (HeldEffect* const each : m_impacts) each->set_on(true), emit(*each, false);
    m_shown = 0;
}

void CManicMinerBotHiddenMovement::begin_play() {
    static const StringId kImpact("actors/characters/manicminerbothidden/fx/impact.bcptl"), kBody("C01_Body_Ch"), kChaseBody("C01_BodyGP_Ch"), kOver("ChaseFinished");
    if (m_impacts.empty())
        if (auto* const effects = static_cast<CFXComponent*>(entity->way(Way::kFX)))
            for (int32_t i = 0; i < kImpacts; ++i)
                if (HeldEffect* const made = effects->begin(kImpact)) m_impacts.push_back(made);
    hide_impacts();
    if (auto* const model = dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater))) model->show_part(kBody, false), model->show_part(kChaseBody, true);
    Blackboard& kept = g_game->kept(GameObject::Kept::kNow);
    const uint32_t section = section_of_level();
    bool over = false;
    if (kept.get(section, kOver, &over) && over) return;
    int32_t stage = kNoStage;
    kept.get(section, stage_kept(), &stage);
    start_stage(stage < 0 ? 0 : stage, stage >= 0);
}

void CManicMinerBotHiddenMovement::renew() {
    CMovementComponent::renew();
    hide_impacts();
}

void CManicMinerBotHiddenMovement::let_go() {
    chase(false);
    for (HeldEffect* const each : m_impacts) shared_effects().give_back(each);
    m_impacts.clear();
    m_shown = 0;
    end_sound(0);
}

void CManicMinerBotHiddenMovement::start_stage(MemoryStream& given) {
    if (m_stage >= 0) tell_level(m_stage, false), m_stage = kNoStage;
    float number = -1;
    uint8_t again = 0;
    given.move_to(0);
    given.read(&number, sizeof number);
    given.read(&again, sizeof again);
    if (const int32_t stage = crt::to_s32(number); stage >= 0 && stage < kStages) start_stage(stage, again != 0);
}

void CManicMinerBotHiddenMovement::start_stage(int32_t number, bool again) {
    static const StringId kBody("FullBody");
    if (uint32_t(number) >= uint32_t(kStages)) return;
    const Stage& stage = kStage[number];
    if (number != 0 || again) entity->show(true);
    if (const LevelPoint* const from = point_of_level(stage.landmark)) entity->put_at(from->at), entity->face(from->angles);
    CAnimationComponent* const animation = animation_of(*entity);
    if (animation) animation->play(StringId(stage.action), 0, 3);
    update_sound(0);
    m_path = animation ? animation->find_action(kBody, StringId(stage.path), false) : nullptr;
    if (m_path) m_stage = number, m_at = 0;
    m_player_is_safe = m_player_is_dead = false;
    chase(true);
    hide_impacts();
    if (again) return;
    g_game->kept(GameObject::Kept::kNow).set(section_of_level(), stage_kept(), number);
    g_game->keep(String("ManicMinerBotStage"), String(stage.start_point), {});
}

void CManicMinerBotHiddenMovement::player_is_dead() {
    m_player_is_dead = true;
    end_sound(kDiesFade);
}

void CManicMinerBotHiddenMovement::player_is_safe() {
    if (m_player_is_safe) return;
    end_sound(kSafeFade);
    m_player_is_safe = true;
}

void CManicMinerBotHiddenMovement::see_whether_dead(bool dead) {
    if (!m_player_is_dead && dead) player_is_dead();
}

void CManicMinerBotHiddenMovement::chase(bool on) {
    if (m_chases == on) return;
    m_chases = on;
    CCameraComponent* const camera = game_camera(game_entities());
    if (on) {
        static const StringId kIts("manicminerbot"), kRun("CAM_ManicMinerBotRun");
        set_fought_kind(kIts);
        ask_music(sound::MusicState::kCombat, 0);
        CLogicCamera* const its = find_level_camera(game_entities(), kRun);
        if (!its) return;
        its->min_extra_z_distance = its->max_extra_z_distance = CTunableManicMinerBotHiddenMovement::s_tunable.camera_extra_z_distance;
        if (camera) camera->show(*its, true, true, true);
        return;
    }
    static const StringId kUsual("CAM_Default");
    set_fought_kind(StringId(""));
    if (music_fights()) ask_music(sound::MusicState::kRelax, 0.5f);
    if (!camera) return;
    if (CMetroidCameraCtrl* const follows = following_camera()) follows->m_target_ends = follows->m_eye_ends = {};
    if (CLogicCamera* const its = find_level_camera(game_entities(), kUsual)) camera->show(*its, false, true, true);
}

// FIX (A): without a player or the drill's collider the original reads through null.
CManicMinerBotHiddenMovement::Here CManicMinerBotHiddenMovement::look() const {
    static const StringId kDrill("Drill");
    const CTunableManicMinerBotHiddenMovement& numbers = CTunableManicMinerBotHiddenMovement::s_tunable;
    Here here;
    if (const CEntity* const its = player()) here.player = its->place.place();
    here.player_is_dead = is_player_dead();
    auto* const colliders = static_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    if (Collider* const drill = colliders ? colliders->find(kDrill) : nullptr; drill && drill->m_shape) {
        if (drill->m_bounds_are_old) drill->find_bounds();
        const Bounds2& bounds = drill->m_bounds;
        here.drill = {canonical(canonical(bounds.least.x + bounds.most.x) * 0.5f), canonical(canonical(bounds.least.y + bounds.most.y) * 0.5f), 0};
        const Bounds3 box = drill->m_shape->box(drill->m_place);
        here.height = canonical(box.most.y - box.least.y);
    }
    here.ahead = canonical(here.drill.x - here.player.x);
    const float off = std::fabs(here.ahead), least = numbers.rubber_band_min_distance, slow = numbers.rubber_band_min_distance_speed_factor;
    if (least < off) {
        const float share = canonical(canonical(off - least) / canonical(numbers.rubber_band_max_distance - least));
        here.speed = canonical(slow + canonical(canonical(numbers.rubber_band_max_distance_speed_factor - slow) * (share <= 0 ? 0.0f : share >= 1 ? 1.0f : share)));
    }
    return here;
}

void CManicMinerBotHiddenMovement::step(float delta) {
    if (m_stage < 0) return;
    see_whether_dead(is_player_dead());
    const Here here = look();
    CMovementComponent::step(canonical(here.speed * delta));
    go_on(delta, here);
    if (m_stage < 0) return;
    update_sound(delta);
    dig(here);
}

void CManicMinerBotHiddenMovement::take_step(float delta) {
    CMovementComponent::take_step(delta);
    if (m_stage < 0 || m_player_is_dead || !m_path) return;
    const Vector3 way = msr::turned(turn_by(entity->place.angles()), path_way(delta)), at = entity->place.place();
    entity->place.put_at({canonical(at.x + way.x), canonical(at.y + way.y), canonical(at.z + way.z)});
    entity->was_placed = true;
}

void CManicMinerBotHiddenMovement::go_on(float delta, const Here& here) {
    m_at = canonical(m_at + (m_player_is_dead ? 0.0f : path_seconds(canonical(here.speed * delta))));
    chase(!m_player_is_safe);
    if (m_chases) keep_camera(here);
    if (!(m_path->seconds <= m_at)) return;
    m_at = m_path->seconds;
    const int32_t stage = m_stage;
    const bool alive = !m_player_is_dead;
    if (alive) {
        if (stage < kStages - 1) chase(false);
        else let_go();
    }
    tell_level(stage, alive);
    m_stage = kNoStage;
}

// FIX (A): without that controller the original reads through null.
void CManicMinerBotHiddenMovement::keep_camera(const Here& here) const {
    CMetroidCameraCtrl* const follows = following_camera();
    if (!follows) return;
    const float half = canonical(canonical(canonical(follows->m_now.field * std::numbers::pi_v<float>) * 0x1.6c16c2p-8f) * 0.5f);   // 0.00555556
    const float across = canonical(crt::f32_tan(half) * follows->eye_offset().z), safe = canonical(across * CTunableManicMinerBotHiddenMovement::s_tunable.camera_safe_zone);
    CMetroidCameraCtrl::Ends ends;
    if (kStage[m_stage].side > 0) {
        ends.least = canonical(here.ahead + across);
        ends.most = ends.least > -safe ? ends.least : -safe;
    } else {
        ends.most = canonical(here.ahead - across);
        ends.least = ends.most < safe ? ends.most : safe;
    }
    follows->m_target_ends = follows->m_eye_ends = ends;
}

void CManicMinerBotHiddenMovement::end_sound(float fade) {
    if (!entity || !sound_is_heard(m_sound)) return;
    game::end_sound(*entity, m_sound, fade);
    m_sound_file = StringId("");
    m_sound_since = 0;
}

void CManicMinerBotHiddenMovement::update_sound(float delta) {
    static const StringId kFollows("actors/manicminer/mminer_follow_loop.wav"), kDestroys("actors/manicminer/mminer_followdestroy_loop.wav");
    constexpr int32_t kMuch = 0x41A00000, kWaits = 0x3F000000;             // 20 and 0.5
    StringId wanted("");
    if (m_stage >= 0 && !m_player_is_safe && !m_player_is_dead) {
        float all = 0;
        for (const Span& each : m_spans) all = canonical(canonical(each.to - each.from) + all);
        wanted = plane::whole(all) >= kMuch ? kDestroys : kFollows;
    }
    if (wanted.empty() || sound_is_heard(m_sound))
        if (wanted == m_sound_file || (!m_sound_file.empty() && plane::whole(m_sound_since) <= kWaits)) {
            m_sound_since = canonical(m_sound_since + delta);
            return;
        }
    end_sound(0);
    m_sound = sound_of(*entity, wanted, {.volume = 1, .near = 1000, .far = 5000, .pitch = 1, .loops = true});
    m_sound_file = wanted;
    m_sound_since = 0;
}

void CManicMinerBotHiddenMovement::dig(const Here& here) {
    static const StringId kDrill("Drill"), kForPlayer("DrillPlayer");
    auto* const colliders = static_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    if (!colliders) return;
    m_span_is_open = false;
    m_spans.clear();
    if (const Collider* const drill = colliders->find(kDrill))
        if (TouchList all; touches(*drill, kHittableProp | kGeneric, all)) {
            std::stable_sort(all.m_touches.begin(), all.m_touches.begin() + all.m_count, [](const Touch& a, const Touch& b) { return a.m_contact.m_at.y < b.m_contact.m_at.y; });
            for (uint32_t i = 0; i < all.m_count; ++i) met(here, all.m_touches[i]);
            if (m_span_is_open) m_spans.push_back({m_span_from, here.height}), m_span_is_open = false;
        }
    if (const Collider* const drill = colliders->find(kForPlayer))
        if (FirstTouch hers; touches(*drill, kHittablePlayer, hers)) met(here, hers.m_touch);
    m_shown = 0;
    if (m_spans.empty()) return hide_impacts();
    for (const Span& each : m_spans) show_impacts(each);
}

void CManicMinerBotHiddenMovement::met(const Here& here, const Touch& touch) {
    const Collider* const its = touch.m_collider.get();
    if (!its) return;                                // FIX (A): the original reads through null
    switch (its->m_whose) {
        case Whose::kNobodys: return;
        case Whose::kBlocks:
            if (Block* const block = find_block(touch)) {
                g_level_blocks->set_state(*block, BlockState::kBroken, false);
                span(here, touch);
            }
            return;
        case Whose::kLevels: return span(here, touch);
        case Whose::kEntitys: break;
    }
    const CEntity* const whose = its->m_part ? its->m_part->entity : nullptr;
    if (!whose || !game_entities().is_a_player(*whose)) return;
    auto* const life = static_cast<CPlayerLifeComponent*>(whose->way(Way::kPlayerLife));
    if (!life) return;                               // FIX (A): the same
    Hit hit;
    hit.m_damage = 100000;
    hit.m_kinds = kManicMinerDrill;
    hit.m_by = entity;
    hit.m_touched = touch.m_collider.get(), hit.m_edge = touch.m_edge, hit.m_contact = touch.m_contact;
    hit.m_whatever = hit.m_always_reacts = true;
    // She looks the way it goes, wherever she is. There by a function, 0x00418CB4
    hit.m_turns_to = Vector3{0, m_stage >= 0 ? canonical(0 - kStage[m_stage].side * (std::numbers::pi_v<float> / 2)) : 0.0f, 0};
    life->hit(hit);
    see_whether_dead(is_player_dead());
}

void CManicMinerBotHiddenMovement::span(const Here& here, const Touch& touch) {
    const float at = canonical(touch.m_contact.m_at.y - canonical(here.drill.y - canonical(here.height * 0.5f))), up = touch.m_contact.m_normal.y;
    if (m_span_is_open) {
        if (up > 0) m_spans.push_back({m_span_from, at}), m_span_is_open = false;
    } else if (up < 0) {
        m_span_from = at, m_span_is_open = true;
    } else if (up > 0) {
        m_spans.push_back({m_spans.empty() ? 0.0f : m_spans.back().to, at});
    }
}

void CManicMinerBotHiddenMovement::show_impacts(const Span& along) {
    if (!entity->way(Way::kFX) || m_stage < 0) return;
    constexpr float kBefore = 300, kDeep = 100, kNearer = 500, kEach = 0.01f;
    const Here here = look();
    const float half = canonical(here.height * 0.5f), x = canonical(here.drill.x + canonical(kStage[m_stage].side * kBefore)), z = canonical(here.drill.z + kDeep);
    const float from = canonical(here.drill.y + canonical(along.from - half)), to = canonical(here.drill.y + canonical(along.to - half));
    const float length = canonical(std::fabs(canonical(to - from)) * kEach), many = length > 1 ? length : 1.0f;
    const int32_t count = crt::to_s32(many), end = m_shown + count;
    for (int32_t i = m_shown; i < int32_t(m_impacts.size()); ++i) {
        HeldEffect& its = *m_impacts[size_t(i)];
        emit(its, i < end);
        if (i >= end) continue;
        // The share is of all effects so far, not of this span's: those of a span behind others gather at its upper end. As in the original.
        const float share = canonical(float(i) / float(count));
        const auto between = [&](float a, float b) { return plane::whole(share) < 0x3F800000 ? canonical(canonical(a * canonical(1.0f - share)) + canonical(b * share)) : b; };
        its.set_place({between(x, x), between(from, to), canonical(between(z, z) + kNearer)});
        its.set_angles({0, 0, 0});
        its.m_object.set_scale({1, 1, 1});
        ++m_shown;
    }
}

}  // namespace msr::game
