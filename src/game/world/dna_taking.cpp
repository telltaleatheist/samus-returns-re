#include "game/world/dna_taking.h"

#include <bit>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/camera/dna_camera.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/camera_animation.h"
#include "game/graphics/held_effect.h"
#include "game/menus/ingame_menu.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/tunables/world_tunables.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/character_movement.h"
#include "game/world/dna_movement.h"
#include "game/world/dna_seal.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/model_joint.h"
#include "game/world/player_change.h"
#include "game/world/script_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

using crt::canonical;

const StringId kDna("ITEM_ADN"), kMetroids("ITEM_METROID_COUNT"), kCatches("dnadata_catch"), kTakesIn("dna_absorb"), kCamera("ADN");

const StringId kAreaOfSeal("collision_camera_004");

constexpr float kFadeAlpha = 0.25f, kBlack[3] = {0, 0, 0};
constexpr float kMapGoes = 0x1.55553ep-1f;            // *0x003C0C90, 0.6667
constexpr float kHalfTurn = 0x1.921fb6p+1f, kTurn = 0x1.921fb6p+2f;

CADNCameraCtrl* dna_camera() {
    const CCameraComponent* const camera = game_camera(game_entities());
    return camera ? dynamic_cast<CADNCameraCtrl*>(camera->controller(kCamera)) : nullptr;
}

template <class Part> Part* part_of(const CEntity& entity, Way which) { return dynamic_cast<Part*>(entity.way(which)); }

// Named after the group: SG_Name has ST_Name_Checkpoint. Empty when the level has none, so the nearest is taken.
std::string start_point_after(const std::string& group) {
    const size_t line = group.find('_');
    if (line == std::string::npos) return "";
    const std::string name = "ST" + group.substr(line) + "_Checkpoint";
    return game_entities().find(StringId(name.c_str()), EntityLists::kAsScripts) ? name : "";
}

bool in_first_level() {
    const CEntity* const samus = game_entities().m_first_player.get();
    const auto* const items = samus ? part_of<CInventoryComponent>(*samus, Way::kInventory) : nullptr;
    return items && items->amount(kDna) == 1.0f && g_game && g_game->m_scenario == StringId("s000_surface");
}

}  // namespace

constinit CClass CADNScannerUserComponent::s_class = a_class<CADNScannerUserComponent, CComponent>("CADNScannerUserComponent");

void CADNScannerUserComponent::declare(Declare<CADNScannerUserComponent>& d) {
    using C = CADNScannerUserComponent;
    d.with_object<&C::creature_dies>("OnADNGeneratingEnemyDeathStart");
    d.function<&C::death_camera_is_over>("OnADNGeneratingEnemyDeathCameraFinished");
}

CADNScannerUserComponent* dna_taking_of(const CEntity& entity) { return dynamic_cast<CADNScannerUserComponent*>(entity.part(StringId("ADNSCANNERUSER"))); }

void CADNScannerUserComponent::pre_begin_play() { go_to(State::kIdle); }

void CADNScannerUserComponent::renew() {
    CComponent::renew();
    m_ends_in = m_goes_in = 0;
    go_to(State::kIdle);
}

void CADNScannerUserComponent::go_to(State next) {
    m_next = next;
    if (!m_steps) enter_next();
}

void CADNScannerUserComponent::enter_next() {
    const State next = m_next, before = m_state;
    if (next != State::kNone && next != before) {
        leave();
        m_state = next;
        enter(before);
    }
    m_next = State::kNone;
}

// One that is entered in a step steps in it, too.
void CADNScannerUserComponent::step(float delta) {
    CComponent::step(delta);
    if (!enabled()) return;
    m_steps = true;
    for (int i = 0; i < 10; ++i) {
        step_state(delta);
        if (m_next == State::kNone) break;
        enter_next();
    }
    m_steps = false;
}

void CADNScannerUserComponent::enter(State before) {
    switch (m_state) {
        case State::kIdle: return begin_idle(before);
        case State::kHoldsOut: return begin_holding_out();
        case State::kTakesIn: m_takes_for = 0, m_took = m_counted = m_music_stays = false; return;   // @ 0x003BFCCC
        case State::kSeesSeal: return begin_seeing_seal();
        case State::kHasEnough: return begin_has_enough();
        default: return;
    }
}

void CADNScannerUserComponent::leave() {
    if (m_state == State::kIdle) end_idle();
    if (m_state == State::kTakesIn) end_taking_in();
    if (m_state == State::kSeesSeal) end_seeing_seal();
}

void CADNScannerUserComponent::step_state(float delta) {
    switch (m_state) {
        case State::kDnaIsThere: return step_dna_is_there(delta);
        case State::kHoldsOut: return step_holding_out(delta);
        case State::kTakesIn: return step_taking_in(delta);
        case State::kSeesSeal: return step_seeing_seal(delta);
        case State::kHasEnough: return step_has_enough(delta);
        default: return;
    }
}

void CADNScannerUserComponent::begin_idle(State before) {
    m_creature = m_dna = EntityHandle();
    if (before != State::kNone)
        if (auto* const moves = part_of<CCharacterMovement>(*entity, Way::kPlayerMovement); moves && !moves->on_ground) moves->on_ground = true, moves->ground_changed();
    if (CLifeComponent* const life = life_of(*entity)) life->m_cannot_be_hurt = life->m_only_reacts = false;
    if (auto* const input = part_of<CInputComponent>(*entity, Way::kInput); input && before != State::kHasEnough) {
        const bool first = in_first_level();
        input->ignore_all(false, first);
        input->ignore_all_for(first ? 1.0f : 0.1f, false);
    }
    unlock_panels();
    let_abilities_unlock(true);
    if (auto* const effects = part_of<CFXComponent>(*entity, Way::kFX)) effects->activate(kTakesIn, false, true);
}

void CADNScannerUserComponent::end_idle() {
    if (g_game) ask_for_samus(*g_game, true, true, StandsUp::kCrouched, StringId(""), false);
    if (CLifeComponent* const life = life_of(*entity)) life->m_cannot_be_hurt = true;
    if (auto* const input = part_of<CInputComponent>(*entity, Way::kInput)) input->ignore_all(true, false);
    lock_panels({.upper = true, .lower = true});
    let_abilities_unlock(false);
}

void CADNScannerUserComponent::creature_dies(CTypedObject* creature) {
    if (auto* const its = dynamic_cast<CEntity*>(creature)) begin_for(*its);   // FIX (A): the original reads through null without it
}

void CADNScannerUserComponent::begin_for(CEntity& creature) {
    m_creature = EntityHandle(&creature);
    const CSpawnPointComponent* const point = point_of(creature);
    m_group = StringId(point && point->spawn_group() ? point->group() : "");
    const auto* const ai = part_of<CAIComponent>(creature, Way::kAI);
    const CCharClassAIComponent* const its = ai ? ai->own() : nullptr;
    m_defeated = its ? its->m_defeated_class : StringId("");
    DeathPlaces places;
    DeathFit fit;
    if (find_places(*entity, creature, m_group.c_str(), places, fit)) {
        m_places = places, m_fit = fit;
        show_death(*entity, creature, m_places, m_fit);
    }
    if (CADNCameraCtrl* const camera = dna_camera()) game_camera(game_entities())->play(*camera, true);
    go_to(State::kCreatureDies);
}

void CADNScannerUserComponent::dna_is_there(CEntity& dna) {
    m_dna = EntityHandle(&dna);
    if (m_places.m_she_stays) move_her(*entity, m_creature.get(), m_places, m_fit);
    if (CADNCameraCtrl* const camera = dna_camera()) {
        camera->follow(&dna);
        camera->aim(0, true);
    }
    if (const CEntity* const its = m_creature.get()) {
        if (const auto* const ai = part_of<CAIComponent>(*its, Way::kAI); ai && !ai->m_tells_point) {
            if (CLifeComponent* const life = life_of(*its)) life->tell_point();
            if (MetroidRadar* const radar = metroid_radar()) radar->metroid_dies(*its);
        }
    }
    go_to(State::kDnaIsThere);
}

void CADNScannerUserComponent::dna_came() { go_to(State::kTakesIn); }

Vector3 CADNScannerUserComponent::hand() const {
    static const StringId kJoint("DC_FXMuzzle");
    Vector3 at = entity->place.place();
    if (entity->way(Way::kAnimation)) place_of_joint(*entity, kJoint, &at);
    return at;
}

void CADNScannerUserComponent::step_dna_is_there(float delta) {
    static const StringId kStands("relaxshot");
    if (m_creature) {
        m_creature_gone_for = 0;
    } else {
        m_creature_gone_for = canonical(m_creature_gone_for + delta);
        if (std::bit_cast<int32_t>(m_creature_gone_for) > 0x3F800000) go_to(State::kHoldsOut);
    }
    if (CAnimationComponent* const plays = animation_of(*entity)) plays->play(kStands, -1.0f, kOnlyAfter);
}

Vector2 CADNScannerUserComponent::way_to_creature() const {
    const CEntity* const its = m_creature ? m_creature.get() : m_dna.get();
    const Vector3 to = its ? its->place.place() : Vector3{0, 0, 0}, at = entity->place.place();
    return {canonical(to.x - at.x), canonical(to.y - at.y)};
}

float seconds_toward(const Vector2& way, const Vector3& angles, float ahead, float whole) {
    const float side = angles.y > 0 ? 1.0f : angles.y < 0 ? -1.0f : 0.0f;
    float angle = canonical(crt::f32_atan2(way.y, way.x) + canonical(side * angles.x));
    if (ahead < 0) angle = canonical(kHalfTurn - angle);
    if (angle < 0) angle = canonical(angle + kTurn);
    if (std::bit_cast<int32_t>(angle) > std::bit_cast<int32_t>(kTurn)) angle = canonical(angle - kTurn);
    return canonical(canonical(whole * angle) * 0x1.45f306p-3f);
}

void CADNScannerUserComponent::point_hand(const StringId& action, float seconds, const Vector2& way) {
    CAnimationComponent* const plays = animation_of(*entity);
    if (!plays) return;
    plays->play(action, seconds);
    plays->hold(true);
    const Action* const held = plays->action_in("Top");        // FIX (A): the original reads through null without one
    if (held) plays->set_time(seconds_toward(way, entity->place.angles(), entity->place.matrix().rows[0][2], held->seconds), false);
}

void CADNScannerUserComponent::show(const StringId& effect) {
    auto* const effects = part_of<CFXComponent>(*entity, Way::kFX);
    HeldEffect* const its = effects ? effects->effect(effect) : nullptr;
    if (!its) return;
    effects->enable(effect, true, true);
    effects->activate(effect, true, false);
    its->m_object.m_with_scene = std::bit_cast<int32_t>(entity->drift_factor) != 0x3F800000;
    its->m_object.m_least_speed = entity->drift_factor;
}

namespace {
void light_for_dna(bool on) {
    if (auto* const menu = g_game ? static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr) menu->m_message.m_dna_comes = on;
}
}  // namespace

void CADNScannerUserComponent::begin_holding_out() {
    static const StringId kHolds("relaxanalogwidedna");
    const Vector2 way = way_to_creature();
    entity->face({0, way.x > 0 ? 0x1.921fb6p+0f : -0x1.921fb6p+0f, 0});
    if (animation_of(*entity)) {
        point_hand(kHolds, 0.3f, way);
        m_draws = false;
        const float seven_tenths = canonical(std::sqrt(canonical(canonical(way.x * way.x) + canonical(way.y * way.y))) * 0.7f);
        m_near = canonical(seven_tenths * seven_tenths);
    }
    show(kCatches);
    m_for = 0;
    if (CADNMovementComponent* const dna = dna_movement_of(m_dna.get())) {
        dna->go();
        if (CScriptComponent* const script = script_of(*m_dna.get())) script->call_own("StartADNAbsorb");
    }
    light_for_dna(true);
}

void CADNScannerUserComponent::step_holding_out(float delta) {
    static const StringId kPulls("relaxanalogwidednapull");
    if (CADNMovementComponent* const dna = dna_movement_of(m_dna.get())) dna->find_way();
    if (std::bit_cast<int32_t>(m_for) > std::bit_cast<int32_t>(0.7f) && animation_of(*entity) && !m_draws) {
        const Vector2 way = way_to_creature();
        if (m_near > canonical(canonical(way.x * way.x) + canonical(way.y * way.y))) {
            point_hand(kPulls, 0.5f, way);
            m_draws = true;
        }
    }
    m_for = canonical(m_for + delta);
}

void CADNScannerUserComponent::take() {
    static const StringId kGets("recievedna"), kLeaks("leak");
    if (CAnimationComponent* const plays = animation_of(*entity)) {
        plays->hold(false);
        plays->play(kGets, -1.0f, kOnlyAfter);
    }
    m_for = 0;
    m_camera_is_back = false;
    if (const CEntity* const dna = m_dna.get()) {                    // FIX (A): the original reads through null without it
        if (auto* const effects = part_of<CFXComponent>(*dna, Way::kFX)) {
            effects->dissolve(0.1f);
            if (HeldEffect* const leak = effects->effect(kLeaks); leak && leak->m_marks >> 24 == HeldEffect::kOfParticles >> 24) leak->set_on(false);
        }
        if (CScriptComponent* const script = script_of(*dna)) script->call_own("FinishADNAbsorb");
    }
    show(kTakesIn);
}

void CADNScannerUserComponent::step_taking_in(float delta) {
    constexpr float kCountsAt = 1.4f, kLasts = 1.6f;
    CEntity* const dna = m_dna.get();
    if (CADNMovementComponent* const its = dna_movement_of(dna)) its->find_way();
    if (m_takes_for >= 0) {
        if (m_took) {
            m_takes_for = -1.0f;
            if (auto* const effects = part_of<CFXComponent>(*entity, Way::kFX)) effects->enable(kCatches, false, false);
        } else {
            m_took = true;
            take();
        }
        m_takes_for = canonical(m_takes_for + delta);
        return;
    }
    const float back_before = CTunableADNScannerUserComponent::s_tunable.follow_camera_exit_interp_in_scene_time;
    if (!m_camera_is_back && back_before > 0 && canonical(kLasts - m_for) < back_before) camera_back(true);
    m_for = canonical(m_for + delta);
    if (!m_counted && std::bit_cast<int32_t>(m_for) >= std::bit_cast<int32_t>(kCountsAt)) {
        m_counted = true;
        if (auto* const items = part_of<CInventoryComponent>(*entity, Way::kInventory)) {
            items->add(kDna, 1.0f);
            items->add(kMetroids, 1.0f);
            tell_of_metroids();
            if (CScriptComponent* const script = dna ? script_of(*dna) : nullptr) script->call_own("IncrementADN");
        }
        light_for_dna(false);
    }
    if (std::bit_cast<int32_t>(m_for) < std::bit_cast<int32_t>(kLasts)) return;
    static const StringId kDefeated("DEFEATED_ENEMIES");
    if (g_game && !m_defeated.empty()) {
        int32_t count = 0;
        g_game->m_board.get(kDefeated.hash(), m_defeated, &count);
        g_game->m_board.set(kDefeated.hash(), m_defeated, count + 1);
    }
    if (in_first_level()) return go_to(State::kSeesSeal);
    keep_game();
    go_to(has_enough(0) ? State::kHasEnough : State::kIdle);
}

void CADNScannerUserComponent::keep_game() const {
    if (g_game) g_game->keep(String("AfterADNScan"), String(start_point_after(m_group.c_str()).c_str()), {});
}

void CADNScannerUserComponent::end_taking_in() {
    if (!m_camera_is_back && (m_next == State::kIdle || m_next == State::kSeesSeal)) camera_back(true);
    if (CEntity* const dna = m_dna.get()) game_entities().delete_later(*dna);
    script::call("CurrentScenario.OnDNAScanningFinished");
}

void CADNScannerUserComponent::camera_back(bool at_once) {
    m_camera_is_back = true;
    if ((m_next == State::kNone ? m_state : m_next) == State::kSeesSeal) {
        m_music_stays = true;
    } else {
        if (m_music_stays) keep_music(false);
        ask_for_music(sound::MusicState::kRelax);
        m_music_stays = false;
    }
    if (CADNCameraCtrl* const camera = dna_camera()) camera->m_is_over = true;
    script::call("Scenario.ActivateDefaultCamera", {!at_once});
}

bool CADNScannerUserComponent::has_enough(int32_t more) const {
    static const StringId kGame("GAME"), kSeal("CurrentDNAMechID"), kLevel("CurrentDNAMechScenario"), kNeeds("CurrentDNAMechMax");
    if (!g_game) return false;
    String seal(""), level("");
    int32_t needs = 0, used = 0;
    Blackboard& board = g_game->m_board;
    if (!board.get(kGame.hash(), kSeal, &seal) || !*seal.c_str()) return false;
    board.get(kGame.hash(), kLevel, &level);
    board.get(kGame.hash(), kNeeds, &needs);
    board.get(StringId(level.c_str()).hash(), StringId(("entity_" + std::string(seal.c_str()) + "_usedDNA").c_str()), &used);
    const CInventoryComponent* const items = items_of_player();
    return int32_t(items ? items->amount(kDna) : 0.0f) + used + more >= needs;   // FIX (A): the original reads through null without them
}

void CADNScannerUserComponent::begin_seeing_seal() {
    const auto& settings = CTunableADNScannerUserComponent::s_tunable;
    const float dark = settings.first_time_fade_step_time;
    g_game->m_first_fade.fade_out(dark, kFadeAlpha, kBlack, true);
    g_game->m_first_fade.fade_in(canonical(dark + settings.first_time_faded_idle_time), dark, kFadeAlpha, kBlack);
    m_seal_step = 0;
    m_seal_for = 0;
    m_seal_is_known = m_camera_is_back = false;
    if (g_sub_areas) g_sub_areas->turn_area(kAreaOfSeal, true, true);
    if (g_sub_areas) g_sub_areas->keep(kAreaOfSeal, kAllSubAreaParts, true);
}

void CADNScannerUserComponent::step_seeing_seal(float delta) {
    const auto& settings = CTunableADNScannerUserComponent::s_tunable;
    const float dark = settings.first_time_fade_step_time, stays_dark = settings.first_time_faded_idle_time;
    ScreenFade& fade = g_game->m_first_fade;
    m_seal_for = canonical(m_seal_for + delta);
    if (m_seal_step == 0) {
        if (!(canonical(dark + canonical(stays_dark * 0.5f)) < m_seal_for)) return;
        script::call("FirstTimeDNAStatueHint.OnEnterWithDNA");
        m_seal_step = 1;
        if (g_minimap) {
            static const StringId kOtherSeals("systemmechdnaoff");
            g_minimap->follow_camera(kMapGoes);
            Minimap::know(kOtherSeals, true);
        }
        lock_panels({.lower = true, .map = true});
        const CCameraComponent* const camera = game_camera(game_entities());
        const auto* const file = camera ? dynamic_cast<const CAnimatedCameraCtrl*>(camera->first()) : nullptr;
        if (file && file->m_animation) m_seal_seconds = file->m_animation->m_seconds, m_seal_for = 0;   // FIX (A): the original reads through null without a file
    } else if (m_seal_step == 1) {
        if (!m_seal_is_known && std::bit_cast<int32_t>(m_seal_for) > std::bit_cast<int32_t>(2.0f)) {
            script::call("FirstTimeDNAStatueHint.SetHintUseDNAExecuted");
            approach_seal("LE_ChozoUnlockAreaDNA", 1, true);
            if (g_minimap) g_minimap->flash_seal();                  // its square, on the map that has gone there. @ 0x0016B900
            m_seal_is_known = true;
        }
        if (!(canonical(canonical(m_seal_seconds - dark) - stays_dark) < m_seal_for)) return;
        fade.fade_out(dark, kFadeAlpha, kBlack, true);
        m_seal_step = 2;
        if (g_minimap) g_minimap->go_back_to_her(kMapGoes);
        keep_game();
    } else if (m_seal_step == 2 && !fade.m_fade_in_waits && !fade.m_rectangle->m_is_fading) {
        fade.fade_in(stays_dark, dark, kFadeAlpha, kBlack);
        go_to(State::kIdle);
    }
}

void CADNScannerUserComponent::end_seeing_seal() {
    if (!m_camera_is_back) camera_back(false);
    if (g_sub_areas) g_sub_areas->keep(kAreaOfSeal, kAllSubAreaParts, false);
}

void CADNScannerUserComponent::begin_has_enough() {
    m_ends_in = 0;
    if (CADNCameraCtrl* const camera = dna_camera()) camera->go_back();
}

void CADNScannerUserComponent::step_has_enough(float delta) {
    static const StringId kLeft("recievednalastendleft"), kRight("recievednalastendright");
    if (m_goes_in > 0) {
        m_goes_in = canonical(m_goes_in - delta);
        if (m_goes_in <= 0) {
            m_goes_in = 0;
            if (CAnimationComponent* const plays = animation_of(*entity)) {
                plays->play(crt::le_or_nan(entity->place.angles().y, 0) ? kLeft : kRight);
                const Action* const action = plays->action_in("FullBody");
                m_ends_in = action ? action->seconds : 0;
            }
            camera_back(true);
        }
    }
    if (!(m_ends_in > 0)) return;
    m_ends_in = canonical(m_ends_in - delta);
    if (crt::gt_or_nan(m_ends_in, 0)) return;
    if (auto* const input = part_of<CInputComponent>(*entity, Way::kInput)) input->ignore_all(false, false);
    m_ends_in = 0;
    go_to(State::kIdle);
}

void CADNScannerUserComponent::happened(int16_t kind) {
    static const StringId kLeft("recievednalastinitleft"), kRight("recievednalastinitright");
    if (kind == 138) {
        static const StringId kGame("GAME"), kSeal("CurrentDNAMechID");
        String seal("");
        if (!g_game || !g_game->m_board.get(kGame.hash(), kSeal, &seal) || !*seal.c_str()) return;
        if (auto* const menu = static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())) menu->say_enough_dna(StringId(seal.c_str()));   // FIX (A): without the menu the original writes through null
        return;
    }
    if (kind != 43) return;
    CAnimationComponent* const plays = animation_of(*entity);
    if (plays && has_enough(0)) plays->play(crt::le_or_nan(entity->place.angles().y, 0) ? kLeft : kRight);
}

}  // namespace msr::game
