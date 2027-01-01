#include "game/world/arachnus.h"

#include <bit>
#include <cmath>
#include <memory>
#include <numbers>
#include <utility>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/camera/camera_component.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/drawer.h"
#include "game/graphics/held_model.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/arachnus_ball.h"
#include "game/world/attack.h"
#include "game/world/collision_component.h"
#include "game/world/death_scene.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/script_component.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassArachnusAIComponent::s_class = a_class<CCharClassArachnusAIComponent, CCharClassBossAIComponent>("CCharClassArachnusAIComponent");
constinit CClass CArachnusAIComponent::s_class = a_class<CArachnusAIComponent, CBossAIComponent>("CArachnusAIComponent");

namespace {

constexpr float kQuarter = std::numbers::pi_v<float> / 2;
constexpr float kWhole = -1.0f;                      // the seconds that the action itself says

bool is_dead(const CEntity& who) {
    const CLifeComponent* const life = life_of(who);
    return life && life->is_dead();
}

// Whether he looks to the side where she isn't.
bool looks_away(CEntity& own, const CEntity& her) {
    const float side = own.place.angles().y, his = own.place.place().x, hers = her.place.place().x;
    return (side > 0 && hers < his) || (side < 0 && hers > his);
}

float g_slanted_view_before = -1.0f;                 // @ 0x00723700, the drawer's from before the camera of his death

}  // namespace

void CCharClassArachnusAIComponent::declare(Declare<CCharClassArachnusAIComponent>& d) {
    using C = CCharClassArachnusAIComponent;
    d.field<&C::m_to_ball>("m_sConvertToArachnusBallAnim", "relax2mb");
    d.property<&C::m_attacks_to_ball>("m_iNumAttacksToArachnusBall", 1);
    d.property<&C::m_least_to_stomp>("m_fMinTimeToStomp", 5.0f);
    d.property<&C::m_most_to_stomp>("m_fMaxTimeToStomp", 15.0f);
    d.field<&C::m_death_camera>("m_sDeathCamera", "actors/characters/arachnus/cameras/death.bccam");
    d.field<&C::m_death_close_camera>("m_sDeathCloseCamera", "actors/characters/arachnus/cameras/deathclose.bccam");
}

void CCharClassArachnusAIComponent::set_defaults() {
    CCharClassBossAIComponent::set_defaults();
    m_follows = Follows::kGround;
}

void CCharClassArachnusAIComponent::after_reading() {
    CCharClassBossAIComponent::after_reading();
    m_chooses_ahead = true;
}

void CCharClassArachnusAIComponent::name_death_cameras() {
    m_death_cameras = {.m_is_named = true,
                       .m_goes_for = m_camera_goes_for,
                       .m_from_afar = {.m_frame = m_camera_from, .m_comes = true, .m_factor = 5, .m_comes_for = m_camera_comes_for, .m_file = m_death_camera},
                       .m_close = {.m_frame = m_camera_from, .m_comes = false, .m_factor = 0, .m_comes_for = 0, .m_file = m_death_close_camera}};
}

bool CCharClassArachnusAIComponent::ignores(const CEntity& own, const Hit& hit) const {
    static const StringId kBack("Back");
    const auto* const its = dynamic_cast<const CCollisionComponent*>(own.way(Way::kCollision));
    return hit.m_touched && !(hit.m_kinds & kSpinAttack) && its && its->kind_of(*hit.m_touched) == kBack;
}

Bounds3 CCharClassArachnusAIComponent::fight_box(const CEntity& own) const { return with_room_around(CCharClassBossAIComponent::fight_box(own), own.place.place()); }

void CCharClassArachnusAIComponent::add_attacks() {
    constexpr float kAny = -1.0f;
    const auto set_up = [](CCharClassAttack& attack, const char* name, const char* action) {
        attack.m_name = StringId(name);
        attack.m_action = StringId(action);
        attack.m_flying = CCharClassAttack::Flying::kNot;
        attack.m_after_fight_began = 0.5f;
        auto preset = std::make_unique<CAttackPreset_Default>();
        preset->set_defaults();
        preset->m_near = preset->m_medium = preset->m_far = 1.0f;
        attack.add_preset(std::move(preset));
    };
    set_up(m_wave, "ENERGYWAVE", "attackenergywave1");
    m_wave.m_most = 600.0f;
    m_wave.add_choice(StringId("attackenergywavejumpback3"), kAny, 800.0f, kAny);
    m_wave.add_choice(StringId("attackenergywavejumpback2"), kAny, 700.0f, kAny);
    m_wave.add_choice(StringId("attackenergywavejumpback1"), kAny, 600.0f, kAny);
    m_wave.add_choice(StringId("attackenergywave1"), kAny, 0, kAny);

    set_up(m_fire, "FIRESPLASH", "attackfiresplashinit");
    m_fire.m_most = 600.0f;
    m_fire.add_choice(StringId("attackfiresplashjumpback3"), kAny, 800.0f, kAny);
    m_fire.add_choice(StringId("attackfiresplashjumpback2"), kAny, 700.0f, kAny);
    m_fire.add_choice(StringId("attackfiresplashjumpback1"), kAny, 600.0f, kAny);
    m_fire.add_choice(StringId("attackfiresplashinit"), kAny, 0, 1.0f);
    m_fire.m_end = StringId("attackfiresplashend");

    set_up(m_stomp, "STOMP", "attackstomp");
    m_stomp.m_near = StringId("attackstomp2");
    m_stomp.m_running = StringId("attackstomprun");
    m_stomp.m_running_near = StringId("attackstomprun2");
    m_stomp.m_most = 700.0f;
}

void CArachnusAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBossAIComponent::take_settings(its, its_own);
    const auto* const own = dynamic_cast<const CCharClassArachnusAIComponent*>(its);
    const auto add = [&](CAttack& attack, const CCharClassAttack* of) {
        m_attacks.append(&attack);
        attack.take_settings(of);
    };
    add(m_wave, own ? &own->m_wave : nullptr);
    add(m_fire, own ? &own->m_fire : nullptr);
    add(m_stomp, own ? &own->m_stomp : nullptr);
}

void CArachnusAIComponent::renew() {
    CBossAIComponent::renew();
    m_attacks_made = 0;
}

void CArachnusAIComponent::draw_stomp() {
    const float least = settings().m_least_to_stomp, share = canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
    m_until_stomp = canonical(least + canonical(canonical(settings().m_most_to_stomp - least) * share));
}

void CArachnusAIComponent::begin_play() {
    static const StringId kDeaths("entity_SG_Arachnus_001_deaths"), kSpringBall("LE_PowerUp_Springball");
    CBossAIComponent::begin_play();
    draw_stomp();
    if (!g_game) return;
    int32_t deaths = 0;
    g_game->m_board.get(section_of_level(), kDeaths, &deaths);
    CEntity* const its = game_entities().find(kSpringBall, EntityLists::kAsScripts);
    if (!its) return;
    its->turn(deaths > 0);
    m_spring_ball = EntityHandle(its);
}

bool CArachnusAIComponent::roll_up() {
    CAnimationComponent* const plays = animation_of(*entity);
    return plays && plays->play(settings().m_to_ball, kWhole, kOnlyAfter);
}

void CArachnusAIComponent::step(float delta) {
    constexpr int32_t kTurns = 3;                    // round, one after the other without an attack
    m_until_stomp = canonical(m_until_stomp - delta);
    CBossAIComponent::step(delta);
    const CEntity* const target = target_of(*entity);
    const auto* const attacks = dynamic_cast<const CAttackComponent*>(entity->way(Way::kAIAttack));
    if (m810 < kTurns || !life_of(*entity) || is_dead(*entity) || !target || !animation_of(*entity) || !attacks || attacks->m_attacks) return;
    if (action_has(*entity, "Ignore Attack") || action_has(*entity, "Turn")) return;
    if (looks_away(*entity, *target) && roll_up()) m810 = 0;
}

void CArachnusAIComponent::attack_ended(const CAttack* attack) {
    static const StringId kStomp("STOMP");
    constexpr float kUnreached = 2.0f;
    CBossAIComponent::attack_ended(attack);
    if (is_dead(*entity) || !target_in_arena() || !m_target_inside) return;
    if (!animation_of(*entity) || !attack || attack->name() == kStomp) return draw_stomp();
    ++m_attacks_made;
    const bool enough = m_until_stomp > 0 && m_attacks_made >= settings().m_attacks_to_ball;
    if (enough || (!m_reached && m_unreached_for > kUnreached)) roll_up();
}

void CArachnusAIComponent::turned_on() {
    CBossAIComponent::turned_on();
    game_entities().m_boss = EntityHandle(entity);
}

void CArachnusAIComponent::fight_changed() {
    CBossAIComponent::fight_changed();
    share_fight(m_ball.get());
}

HitResult CArachnusAIComponent::met_hit(Hit& hit) {
    if (const HitResult result = CBossAIComponent::met_hit(hit); result != HitResult::kNothing) return result;
    return hit.m_kinds & kSpinAttack ? HitResult::kHurt : HitResult::kNothing;
}

void CArachnusAIComponent::happened(int16_t kind, NamedValues* arguments) {
    constexpr int16_t kIsBall = 92, kSheTurns = 98, kDrops = 189;
    CBossAIComponent::happened(kind, arguments);
    if (kind == kIsBall) become_ball();
    if (kind == kDrops) drop_spring_ball();
    if (kind != kSheTurns) return;
    CEntity* const her = target_of(*entity);
    if (her && her->way(Way::kSamusMovement)) her->face({0, her->place.place().x < entity->place.place().x ? kQuarter : -kQuarter, 0});
}

Collider* CArachnusAIComponent::spawn_shape() const {
    const CEntity* const its = m_ball.get();
    const CSpawnPointComponent* const point = its && its->way(Way::kLife) ? point_of(*its) : nullptr;
    return point ? point->m_area.get() : nullptr;
}

StringId CArachnusAIComponent::spawn_route() const {
    const CEntity* const its = m_ball.get();
    const auto* const ai = its ? dynamic_cast<const CAIComponent*>(its->way(Way::kAI)) : nullptr;
    return ai ? ai->spawn_route() : CBossAIComponent::spawn_route();
}

void CArachnusAIComponent::become_ball() {
    m_attacks_made = 0;
    CEntity* const its = m_ball.get();
    if (is_dead(*entity) || !its) return;
    entity->turn(false);
    its->turn(true);
    its->put_at(entity->place.place(), false);
    its->face(entity->place.angles());
    if (auto* const mine = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) {
        auto* const effects = dynamic_cast<CFXComponent*>(its->way(Way::kFX));
        if (mine->m_hurt_left > 0 && effects) effects->show_hurt(mine->m_hurt_left);
        mine->end_hurt();
    }
    if (CAnimationComponent* const plays = animation_of(*its)) plays->play(plays->m_default, 0, kAgain);
    if (auto* const model = dynamic_cast<CModelUpdaterComponent*>(its->way(Way::kModelUpdater)); model && model->m_held) model->m_held->m_object.step_at_once(0, false);
}

void CArachnusAIComponent::drop_spring_ball() {
    static const StringId kMouth("C01_Fang_SKN"), kPosition("SpringBallPosition"), kDrop("drop");
    CEntity* const its = m_spring_ball.get();
    if (!its) return;
    its->turn(true);
    if (Vector3 at; place_of_joint(*entity, kMouth, &at)) {
        its->put_at(at, false);
        its->place.take_angles(entity->place.angles());
        its->was_placed = true;
        g_game->m_board.set(section_of_level(), kPosition, at);
    }
    if (CAnimationComponent* const plays = animation_of(*its); plays && plays->play(kDrop)) plays->step(0);
}

// The camera needs him 500 from her, and from an end of the arena as much and her own size. One who isn't in the room any more, or is past its right end, is put back in with him.
bool CArachnusAIComponent::make_room(CEntity& her) {
    static const StringId kRoom("collision_camera_006");
    constexpr float kApart = 500.0f, kInside = 100.0f, kHisPlace = 1000.0f, kSheStands = 46.0f, kSheIsBall = -38.0f;
    const bool turns = looks_away(*entity, her);
    if (turns) entity->face({0, entity->place.angles().y > 0 ? -kQuarter : kQuarter, 0});
    const bool any = m_path.lines() > 0;
    const float right = m_arena_right ? m_arena_right->x : any ? m_path.line(m_path.lines() - 1).to.x : 0;
    const Vector3 his = entity->place.place(), hers = her.place.place();
    const SubAreaState* const now = g_sub_areas ? g_sub_areas->now() : nullptr;
    if (!now || now->m_area->m_name != kRoom || hers.x > right) {
        her.put_at({canonical(right - kInside), canonical(his.y + (her.way(Way::kSamusMovement) ? kSheStands : kSheIsBall)), his.z}, false);
        entity->put_at({canonical(right - kHisPlace), his.y, his.z}, false);
        return true;
    }
    if (!(std::fabs(canonical(his.x - hers.x)) < kApart)) return turns;
    const bool to_right = hers.x > his.x;
    const float end = to_right ? right : m_arena_left ? m_arena_left->x : any ? m_path.line(0).from.x : 0;
    const float past = to_right ? kApart : -kApart;
    if (std::fabs(canonical(his.x - end)) > canonical(her.mC0 + kApart)) her.put_at({canonical(his.x + past), hers.y, hers.z}, false);
    else entity->put_at({canonical(his.x - past), his.y, his.z}, false);
    return true;
}

void CArachnusAIComponent::show_death(bool close) {
    CCameraComponent* const camera = game_camera(game_entities());
    if (!camera) return;
    script::call("Scenario.ActivateDefaultCamera");
    const DeathCameras& cameras = settings().death_cameras(*entity);
    const DeathCameras::Camera& which = close ? cameras.m_close : cameras.m_from_afar;
    camera->play_file(death_camera_options(cameras, which), which.m_file, entity, {death_begins, death_was_shown});
}

// Left out: a function of the level's script, "OnArachnusDead", which it doesn't have.
void CArachnusAIComponent::died(const Hit& hit) {
    CEntity* const her = target_of(*entity);
    show_death(her && make_room(*her));
    if (CLifeComponent* const its = m_ball.get() ? life_of(*m_ball.get()) : nullptr) its->die(false, true);
    CBossAIComponent::died(hit);
}

void CArachnusAIComponent::death_begins() {
    if (CEntity* const player = game_entities().m_player.get())
        if (auto* const input = dynamic_cast<CInputComponent*>(player->way(Way::kInput))) input->ignore_all(true, false);
    g_slanted_view_before = std::exchange(g_drawer->m_slanted_view, -1.0f);
}

void CArachnusAIComponent::death_was_shown() {
    static const StringId kLevel("s020_area2"), kBeaten("BattleFinished"), kSpringBall("LE_PowerUp_Springball"), kColumn("springballiconX"), kRow("springballiconY");
    if (CEntity* const player = game_entities().m_player.get())
        if (auto* const input = dynamic_cast<CInputComponent*>(player->way(Way::kInput))) input->ignore_all(false, false);
    g_game->m_board.set(kLevel.hash(), kBeaten, true);
    g_drawer->m_slanted_view = g_slanted_view_before;   // the last thing there
    const CEntity* const its = game_entities().find(kSpringBall, EntityLists::kAsScripts);
    if (!its || !g_minimap || !g_minimap->m_shown) return;
    const Vector3 at = its->place.place();
    MinimapCell* const cell = g_minimap->cell_at({at.x, at.y});
    if (!cell || !cell->m_square) return;
    g_game->m_board.set(kLevel.hash(), kColumn, int32_t(cell->m_square->m_column));
    g_game->m_board.set(kLevel.hash(), kRow, int32_t(cell->m_square->m_row));
    g_minimap->m_shown->update(*cell);
}

}  // namespace msr::game
