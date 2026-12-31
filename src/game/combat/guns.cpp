#include "game/combat/guns.h"

#include <bit>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/space.h"
#include "game/combat/added_speed.h"
#include "game/combat/shots.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/menus/placement.h"
#include "game/menus/tank_signs.h"
#include "game/reflection/declare.h"
#include "game/tunables/samus_tunables.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/bomb_movement.h"
#include "game/world/boss_ai.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/fire_component.h"
#include "game/world/grapple_beam.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/movement.h"
#include "game/world/projectile_movement.h"
#include "game/world/reserve_tanks.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CGun::s_class = an_abstract_class<CGun, CTypedObject>("CGun");
constinit CClass CPrimaryGun::s_class = an_abstract_class<CPrimaryGun, CGun>("CPrimaryGun");
constinit CClass CBeamGun::s_class = an_abstract_class<CBeamGun, CPrimaryGun>("CBeamGun");
constinit CClass CPowerBeamGun::s_class = a_class<CPowerBeamGun, CBeamGun>("CPowerBeamGun");
constinit CClass CIceBeamGun::s_class = a_class<CIceBeamGun, CBeamGun>("CIceBeamGun");
constinit CClass CWaveBeamGun::s_class = a_class<CWaveBeamGun, CBeamGun>("CWaveBeamGun");
constinit CClass CPlasmaBeamGun::s_class = a_class<CPlasmaBeamGun, CBeamGun>("CPlasmaBeamGun");
constinit CClass CSpazerBeamGun::s_class = a_class<CSpazerBeamGun, CBeamGun>("CSpazerBeamGun");
constinit CClass CBombGun::s_class = a_class<CBombGun, CPrimaryGun>("CBombGun");
constinit CClass CGrappleBeamGun::s_class = a_class<CGrappleBeamGun, CPrimaryGun>("CGrappleBeamGun");
constinit CClass CSecondaryGun::s_class = an_abstract_class<CSecondaryGun, CGun>("CSecondaryGun");
constinit CClass CPowerBombGun::s_class = a_class<CPowerBombGun, CSecondaryGun>("CPowerBombGun");
constinit CClass CMissileBaseGun::s_class = an_abstract_class<CMissileBaseGun, CSecondaryGun>("CMissileBaseGun");
constinit CClass CMissileGun::s_class = a_class<CMissileGun, CMissileBaseGun>("CMissileGun");
constinit CClass CSuperMissileGun::s_class = a_class<CSuperMissileGun, CMissileBaseGun>("CSuperMissileGun");

namespace {

// The flags for what is fired as an actor of its own. 0x00706AF0, set by 0x0062D000.
constexpr uint8_t kFired = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;

// @ 0x00707F68, 0x00707F74, 0x00707F6C, 0x00707F70
const StringId& missile_part() { static const StringId its("C01_Missile_Ch"); return its; }
const StringId& super_missile_part() { static const StringId its("C01_SuperMissile_Ch"); return its; }
const StringId& shut_part() { static const StringId its("C01_MuzzleClosed_Ch"); return its; }
const StringId& open_part() { static const StringId its("C01_MuzzleOpened_Ch"); return its; }

// The one that a tag of its action names, as inside the Metroid Queen, or the usual one.
StringId named_actor(const CEntity& by, const char* tag, const StringId& usual) {
    static const uint32_t kActor = name_hash("CharClass");
    const ActionCall::Span* const says = action_tag(by, tag);
    if (!says || !says->arguments) return usual;
    String name;
    return says->arguments->get(kActor, &name) ? StringId(name.c_str()) : StringId("");
}

const StringId& bomb_actor() { static const StringId its("bomb"); return its; }   // @ 0x00707F1C, whatever the gun's own actor is
StringId bomb_actor(const CEntity& by) { return named_actor(by, "Tweak Bomb CharClass", bomb_actor()); }

const StringId& power_bomb_actor() { static const StringId its("powerbomb"); return its; }   // @ 0x00708AEC, the same

// FIX (A): the original reads through null without a model.
void show_part_of(const CEntity& entity, const StringId& name, bool shown) {
    CComponent* const updater = entity.way(Way::kModelUpdater);
    DrawnModel* const drawn = updater ? updater->drawn_model() : nullptr;
    if (ObjectMeshId* const part = drawn && drawn->model() ? drawn->model()->find_id(name.hash()) : nullptr) part->m_shown = shown;
}

// Where the one is who lays it, with the numbers of its kind.
void lay(CBombMovement& bomb, CEntity& by, const auto& numbers) {
    Vector3 at{0, 0, 0}, angles{0, 0, 0};
    bomb.where_laid(by, &at, &angles);
    bomb.entity->put_at(at);
    bomb.entity->face(angles);
    bomb.set_shooter(&by);
    bomb.m_hit.m_damage = numbers.damage;
    bomb.m_hit.m_kinds = numbers.source.kinds;
    bomb.m_hit.m6C = numbers.heat;
    bomb.m_hit.m70 = 0;
}

}  // namespace

bool CGun::is_owned() const {
    if (m_item.empty()) return true;
    const CInventoryComponent* const items = items_for(*m_entity);
    return items && items->amount(m_item) > 0;       // FIX (A): the original reads through null without one
}

bool CGun::can_charge(int32_t kind) const {
    if (!m_charges) return false;
    if (kind == FireKind::kBurst) return !action_has(*m_entity, "Cant Fire");
    const auto* const items = kind == 1 ? static_cast<const CInventoryComponent*>(m_entity->way(Way::kInventory)) : nullptr;
    return items && items->amount(StringId("ITEM_WEAPON_CHARGE_BEAM")) > 0;
}

bool CGun::can_fire() const { return m_between <= 0 || m_between <= crt::canonical(g_game->m_game_time - m_fired_at); }

bool CGun::may_change() const {
    constexpr int32_t kAfter = 0x3E4CCCCD;           // 0.2 seconds
    return std::bit_cast<int32_t>(crt::canonical(g_game->m_game_time - m_fired_at)) > kAfter;
}

void CGun::tell(std::initializer_list<script::ScriptValue> values) const {
    if (CScriptComponent* const script = script_of(*m_entity)) script->call_own(m_tells.c_str(), values);
}

void CGun::fired(const FireKind& how) {
    m_fired_at = g_game->m_game_time;
    show_fired(how);
}

CGun::Aimed CGun::aimed() const {
    static const StringId kTop("Top"), kMuzzle("DC_Shot");
    Aimed out;
    if (const CAnimationComponent* const its = animation_of(*m_entity)) {
        if (const auto* const top = its->m_tree ? dynamic_cast<const CSamusBaseAnimationNode*>(its->m_tree->node(kTop)) : nullptr) out.aims = top->m_aims;
        if (const auto* const aim = dynamic_cast<const CAimComponent*>(m_entity->way(Way::kAim)))   // FIX (A): the original reads through null
            aim->direct_shot(out.aims, &out.direction);
    }
    out.muzzle = m_entity->place.place();
    CComponent* const model = m_entity->way(Way::kModelUpdater);
    Matrix joint;
    if (DrawnModel* const drawn = model ? model->drawn_model() : nullptr; drawn && drawn->joint_place(kMuzzle, joint))
        out.muzzle = {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
    return out;
}

bool CBeamGun::fire_one(Beam beam, const FireKind& how, const BeamNumbers& numbers, const Aimed& its) const {
    const bool through = beam != Beam::kPower && beam != Beam::kIce;
    Shot* const shot = g_shots.take(beam);
    if (!shot) return false;
    shot->m_at = its.muzzle, shot->m_direction = its.direction;
    shot->m_goes_through_blocks = through;
    shot->m_bits = numbers.kinds;
    shot->m_damage = numbers.damage;
    shot->m_charged_factor = numbers.charged_factor;
    shot->m_metroid_factor = numbers.metroid_factor;
    shot->m14 = numbers.heat;
    shot->m18 = numbers.heat_of_shot;
    shot->m_added_speed = added_speed(*m_entity, its.direction, its.aims);
    shot->begin(how, const_cast<CBeamGun*>(this), m_entity, false);
    if (leave_gun(*shot, m_entity, its.muzzle, its.direction, !through)) shot->m_flies = false;
    return true;
}

bool BurstPlaces::place(uint32_t number, const Vector3& ahead, const Vector3& side, Vector3* out) const {
    constexpr float kUnit = 0x1.0002p-15f;           // of the 15 bits of a drawn number
    if (m_left || !(*m_shoots)[number][m_pattern]) return false;
    float along = m_ahead;
    if (m_least_ahead < 1) {
        const float drawn = canonical(static_cast<float>(crt::random() & 0x7FFF) * kUnit);
        along = canonical(canonical(m_least_ahead + canonical(drawn * canonical(1.0f - m_least_ahead))) * m_ahead);
    }
    const float across = canonical(m_from + canonical(canonical(canonical(m_to - m_from) / float(kPlaces - 1)) * static_cast<float>(number)));
    if (m_draws_again) crt::random();
    *out = {canonical(canonical(ahead.x * along) + canonical(side.x * across)), canonical(canonical(ahead.y * along) + canonical(side.y * across)),
            canonical(canonical(ahead.z * along) + canonical(side.z * across))};
    return true;
}

bool BurstPlaces::any_place(const Vector3& ahead, const Vector3& side, Vector3* out) const {
    for (uint32_t i = 0; i < kPlaces; ++i)
        if (place(i, ahead, side, out)) return true;
    return false;
}

void BurstPlaces::next() {
    if (m_left) return void(--m_left);
    m_left = m_passes_over;
    m_pattern = (m_pattern + 1) % m_patterns;
}

namespace {

Vector3 side_of(const Vector3& way) { return {-way.y, way.x, way.z}; }   // as the original has it
Vector3 sum(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }

void shake(const StringId& name, const Vector3& way) {
    if (!name.empty()) shake_camera(name, way);
}

// The Aeion that a shot costs in the Beam Burst.
float cost_of(const auto& its) { return std::bit_cast<int32_t>(g_time_speed) == std::bit_cast<int32_t>(1.0f) ? its.boost_energy : its.boost_energy_with_phase; }

}  // namespace

bool CBeamGun::fire_or_burst(Beam beam, const FireKind& how, const BeamNumbers& numbers, BurstPlaces& burst, const StringId& shakes) const {
    const Aimed its = aimed();
    if (how.m_kind != FireKind::kBurst || !how.m_charged) return fire_one(beam, how, numbers, its);
    bool left = true;
    for (uint32_t i = 0; left && i < BurstPlaces::kPlaces; ++i) {
        Vector3 from;
        if (!burst.place(i, its.direction, side_of(its.direction), &from)) continue;
        Aimed one = its;
        one.muzzle = sum(its.muzzle, from);
        if (left = fire_one(beam, how, numbers, one); left) shake(shakes, its.direction);
    }
    burst.next();
    return left;
}

bool CBeamGun::fire_three(Beam beam, const FireKind& how, const BeamNumbers& numbers, float to_the_side, BurstPlaces (&burst)[3], const StringId& shakes) const {
    const Aimed its = aimed();
    const Vector3 side = side_of(its.direction);
    const bool bursts = how.m_kind == FireKind::kBurst && how.m_charged;
    const struct { float by; BurstPlaces& from; } kAll[] = {{-to_the_side, burst[2]}, {to_the_side, burst[0]}, {0.0f, burst[1]}};
    for (const auto& [by, places] : kAll) {
        Vector3 from{0, 0, 0};
        const bool shoots = !bursts || places.any_place(its.direction, side, &from);
        if (bursts) places.next();
        if (!shoots) continue;
        Aimed one = its;
        one.muzzle = sum(sum(its.muzzle, {canonical(side.x * by), canonical(side.y * by), canonical(side.z * by)}), from);
        if (fire_one(beam, how, numbers, one) && bursts) shake(shakes, its.direction);
    }
    return true;
}

// Left out, of all beams: what the displays are told.
bool CPowerBeamGun::fire(const FireKind& how) {
    if (!can_fire()) return false;
    const CTunablePowerBeam& its = CTunablePowerBeam::s_tunable;
    const BeamNumbers numbers{its.source.kinds, its.damage, its.charge_damage_factor, how.m_kind == FireKind::kBurst ? its.boost_metroid_damage_factor : 1.0f, its.heat, 0};
    const bool left = fire_or_burst(Beam::kPower, how, numbers, m_burst, StringId());
    tell({how.m_charged && m_charges});
    return left;
}

bool CIceBeamGun::fire(const FireKind& how) {
    if (!can_fire()) return false;
    const CTunableIceBeam& its = CTunableIceBeam::s_tunable;
    if (!fire_one(Beam::kIce, how, {its.source.kinds, its.damage, its.charge_damage_factor, its.metroid_damage_factor, its.heat, 0}, aimed())) return false;
    tell({how.m_charged && m_charges});
    return true;
}

namespace {

// Of the three beams that have numbers of their own for the Beam Burst.
BeamNumbers numbers_of(const auto& its, const FireKind& how) {
    const bool burst = how.m_kind == FireKind::kBurst;
    const float heat = !burst ? its.max_heat : how.m_charged ? its.boost_burst_max_heat : its.boost_max_heat;
    const float heat_of_shot = !burst ? its.heat_per_shot : how.m_charged ? its.heat_per_boost_burst_shot : its.heat_per_boost_shot;
    return {its.source.kinds, its.damage, its.charge_damage_factor, burst ? its.boost_metroid_damage_factor : 1.0f, heat, heat_of_shot};
}

constexpr Color kViolet{0x1.64dd3p-1f, 0x1.4395810624dd3p-3f, 0x1.6f1aap-1f, 1};

}  // namespace

bool CWaveBeamGun::fire(const FireKind& how) {
    if (!can_fire()) return false;
    const CTunableWaveBeam& its = CTunableWaveBeam::s_tunable;
    const bool left = fire_or_burst(Beam::kWave, how, numbers_of(its, how), m_burst, its.boost_burst_camera_fx);
    tell({how.m_charged && m_charges, how.m_kind == FireKind::kBurst});
    return left;
}

bool CPlasmaBeamGun::fire(const FireKind& how) {
    const CTunablePlasmaBeam& its = CTunablePlasmaBeam::s_tunable;
    if (!can_fire()) return false;
    fire_three(Beam::kPlasma, how, numbers_of(its, how), its.perpendicular_offset, m_burst, its.boost_burst_camera_fx);
    tell({how.m_charged && m_charges, how.m_kind == FireKind::kBurst});
    return true;
}

bool CSpazerBeamGun::fire(const FireKind& how) {
    const CTunableSpazerBeam& its = CTunableSpazerBeam::s_tunable;
    if (!can_fire()) return false;
    fire_three(Beam::kSpazer, how, numbers_of(its, how), its.perpendicular_offset, m_burst, its.boost_burst_camera_fx);
    tell({how.m_charged && m_charges, how.m_kind == FireKind::kBurst});
    return true;
}

float CWaveBeamGun::burst_cost() const { return cost_of(CTunableWaveBeam::s_tunable); }
float CPlasmaBeamGun::burst_cost() const { return cost_of(CTunablePlasmaBeam::s_tunable); }
float CSpazerBeamGun::burst_cost() const { return cost_of(CTunableSpazerBeam::s_tunable); }

Color CGun::burst_color() const { return {1, 1, 1, 1}; }
Color CWaveBeamGun::burst_color() const { return kViolet; }
Color CPlasmaBeamGun::burst_color() const { return {0, 1, 0.15f, 1}; }
Color CSpazerBeamGun::burst_color() const { return kViolet; }

bool CBombGun::can_fire() const {
    static const StringId kItem("ITEM_WEAPON_BOMB");
    if (!CGun::can_fire() || !g_entity_store || g_entity_store->at_rest(bomb_actor(*m_entity)) < 1) return false;
    const CInventoryComponent* const items = items_of_player();
    return items && items->amount(kItem) >= 1.0f;
}

bool CBombGun::fire(const FireKind&) {
    static const StringId kMovement("MOVEMENT");
    if (!can_fire()) return false;
    const StringId actor = bomb_actor(*m_entity);
    CEntity* const bomb = make_entity(game_entities(), actor.c_str(), g_actor_classes ? g_actor_classes->find(actor) : nullptr, kFired);   // 0x001C8540
    if (!bomb) return false;
    auto* const its = dynamic_cast<CBombMovement*>(bomb->part(kMovement));
    if (!its) return tell(), true;
    lay(*its, *m_entity, CTunableBomb::s_tunable);
    const auto* const ball = dynamic_cast<const CMovementComponent*>(m_entity->way(Way::kMovement));
    if (Collider* const ground = ball ? ball->kept_touch.m_collider.get() : nullptr; ground && ground->m_layers & kRotating) its->ride(ground);
    if (const CEntity* const boss = game_entities().m_boss.get())
        if (auto* const ai = dynamic_cast<CBossAIComponent*>(boss->way(Way::kAI))) ai->bomb_laid(*bomb);
    tell();
    return true;
}

// FIX (A): the beam's actor goes a little later, and forgets the gun; the original's keeps a pointer to it.
CGrappleBeamGun::~CGrappleBeamGun() {
    CGrappleBeamComponent* const its = beam();
    if (!its) return;
    its->m_gun = nullptr;
    game_entities().delete_later(*its->entity);
}

CGrappleBeamComponent* CGrappleBeamGun::beam() const {
    static const StringId kMovement("MOVEMENT");
    const CEntity* const its = m_beam.get();
    return its ? dynamic_cast<CGrappleBeamComponent*>(its->part(kMovement)) : nullptr;
}

void CGrappleBeamGun::pre_begin_play() {
    static const StringId kActor("grapplebeam");     // whatever the gun's own actor is
    if (CEntity* const before = m_beam.get()) game_entities().delete_later(*before);
    m_beam = {};
    CEntity* const made = make_entity(game_entities(), kActor.c_str(), g_actor_classes ? g_actor_classes->find(kActor) : nullptr, kListed | kBeginsPlay | kFromStore | kWaitsForGroup);   // 0x001C8540
    if (!made) return;
    m_beam = EntityHandle(made);
    if (CGrappleBeamComponent* const its = beam()) its->m_samus = EntityHandle(m_entity), its->m_gun = this;
}

// FIX (A), in all of these: without a beam or one of her parts the original reads through null.
void CGrappleBeamGun::go_back(CGunComponent& guns, bool unless_fires) const {
    const auto* const aim = dynamic_cast<const CAimComponent*>(m_entity->way(Way::kAim));
    if (!aim || guns.m_gun_before.empty()) return;
    if (guns.m_chosen_by == GunChosenBy::kLock && aim->m_locked_on) return;
    if (m_is_kept || aim->m_takes_hold) return;
    if (const CGrappleBeamComponent* const its = beam(); its && !its->may_fly()) return;
    if (unless_fires && guns.m_fire && guns.m_fire->m_gun == this) return;
    guns.go_back();
}

void CGrappleBeamGun::step_in_use() {
    if (auto* const guns = dynamic_cast<CGunComponent*>(m_entity->way(Way::kGun))) go_back(*guns, true);
}

void CGrappleBeamGun::landed() {
    m_is_kept = false;
    if (auto* const guns = dynamic_cast<CGunComponent*>(m_entity->way(Way::kGun))) go_back(*guns, false);
}

void CGrappleBeamGun::put_away() {
    m_is_kept = false;
    if (CGrappleBeamComponent* const its = beam()) its->rest();
    CPrimaryGun::put_away();
}

int CGrappleBeamGun::pressed() {
    if (CGrappleBeamComponent* const its = beam()) its->button_pressed();
    return 1;
}

int CGrappleBeamGun::let_go() {
    if (auto* const guns = dynamic_cast<CGunComponent*>(m_entity->way(Way::kGun))) guns->mAC = false;
    if (CGrappleBeamComponent* const its = beam()) its->button_let_go();
    return 0;
}

void CGrappleBeamGun::jump_pressed() {
    CGrappleBeamComponent* const its = beam();
    const auto* const moves = dynamic_cast<const CSamusMovement*>(m_entity->way(Way::kSamusMovement));
    if (its && its->holds() && moves && (moves->hangs_by_grapple() || moves->swings_by_grapple())) its->ask_to_let_go();
    if (its && moves && action_has(*m_entity, "Spin Jump")) its->rest();
}

void CGrappleBeamGun::turns() {
    if (CGrappleBeamComponent* const its = beam(); its && !its->holds()) its->rest();
}

bool CGrappleBeamGun::holds_laser() const {
    const CGrappleBeamComponent* const its = beam();
    return its && !its->rests();
}

bool CGrappleBeamGun::may_change() const { return !m_is_kept && !holds_laser(); }

bool CGrappleBeamGun::can_fire() const {
    const CGrappleBeamComponent* const its = beam();
    return CGun::can_fire() && its && its->may_fly();
}

bool CGrappleBeamGun::fire(const FireKind& how) {
    if (!can_fire()) return false;
    CEntity* const its = m_beam.get();
    its->turn(true);
    if (!its->group)
        if (ScenarioEntities* const group = m_entity->group ? m_entity->group : game_entities().m_scenario) group->add(its);
    beam()->fly();
    beam()->m_hit.m_damage = damage();
    tell({how.m_charged && m_charges});
    return true;
}

void CGrappleBeamGun::beam_rests() {
    CEntity* const its = m_beam.get();
    if (!its) return;
    const auto* const moves = dynamic_cast<const CSamusMovement*>(m_entity->way(Way::kSamusMovement));
    if (!moves || !moves->in_air) m_is_kept = false;
    its->turn(false);
    if (ScenarioEntities* const group = its->group ? its->group : game_entities().m_scenario) group->remove(its);
}

void CGrappleBeamGun::beam_holds() {
    const auto* const guns = dynamic_cast<const CGunComponent*>(m_entity->way(Way::kGun));
    const CGrappleBeamComponent* const its = beam();
    const CGrapplePointComponent* const point = its ? its->held() : nullptr;
    m_is_kept = point && point->kind() == GrappleKind::kSwing && guns && !guns->m_gun_before.empty();
}

float CGrappleBeamGun::damage() const { return CTunableGrappleBeamGun::s_tunable.damage; }

// It asks for the usual actor, inside the Metroid Queen too.
bool CPowerBombGun::can_fire() const {
    const CInventoryComponent* const items = items_of_player();
    return items && items->amount(m_left_item) > 0 && g_entity_store && g_entity_store->at_rest(power_bomb_actor()) > 0;
}

float CPowerBombGun::left() const {
    const CInventoryComponent* const items = items_of_player();
    return items ? items->amount(m_left_item) : 0;   // FIX (A): the original reads through null without one
}

float CPowerBombGun::most() const {
    const CInventoryComponent* const items = items_of_player();
    return items ? items->amount(m_item) : 0;
}

bool CPowerBombGun::fire(const FireKind&) {
    static const StringId kMovement("MOVEMENT");
    if (!can_fire()) return false;
    const StringId actor = named_actor(*m_entity, "Tweak Power Bomb CharClass", power_bomb_actor());
    CEntity* const bomb = make_entity(game_entities(), actor.c_str(), g_actor_classes ? g_actor_classes->find(actor) : nullptr, kFired);   // 0x001C8540
    if (!bomb) return false;
    if (auto* const items = dynamic_cast<CInventoryComponent*>(m_entity->way(Way::kInventory))) items->set(m_left_item, items->amount(m_left_item) - 1);
    g_game->m_power_bomb = EntityHandle(bomb);       // 0x0026D0CC
    auto* const its = dynamic_cast<CBombMovement*>(bomb->part(kMovement));
    if (!its) return tell(), true;
    lay(*its, *m_entity, CTunablePowerBomb::s_tunable);
    tell();
    return true;
}

float CPowerBeamGun::damage() const { return CTunablePowerBeam::s_tunable.damage; }
float CPowerBeamGun::charged_factor() const { return CTunablePowerBeam::s_tunable.charge_damage_factor; }
uint32_t CPowerBeamGun::kinds() const { return CTunablePowerBeam::s_tunable.source.kinds; }
float CIceBeamGun::damage() const { return CTunableIceBeam::s_tunable.damage; }
float CIceBeamGun::charged_factor() const { return CTunableIceBeam::s_tunable.charge_damage_factor; }
uint32_t CIceBeamGun::kinds() const { return CTunableIceBeam::s_tunable.source.kinds; }
float CWaveBeamGun::damage() const { return CTunableWaveBeam::s_tunable.damage; }
float CWaveBeamGun::charged_factor() const { return CTunableWaveBeam::s_tunable.charge_damage_factor; }
uint32_t CWaveBeamGun::kinds() const { return CTunableWaveBeam::s_tunable.source.kinds; }
float CPlasmaBeamGun::damage() const { return CTunablePlasmaBeam::s_tunable.damage; }
float CPlasmaBeamGun::charged_factor() const { return CTunablePlasmaBeam::s_tunable.charge_damage_factor; }
uint32_t CPlasmaBeamGun::kinds() const { return CTunablePlasmaBeam::s_tunable.source.kinds; }
float CSpazerBeamGun::damage() const { return CTunableSpazerBeam::s_tunable.damage; }
float CSpazerBeamGun::charged_factor() const { return CTunableSpazerBeam::s_tunable.charge_damage_factor; }
uint32_t CSpazerBeamGun::kinds() const { return CTunableSpazerBeam::s_tunable.source.kinds; }
float CBombGun::damage() const { return CTunableBomb::s_tunable.damage; }
uint32_t CBombGun::kinds() const { return CTunableBomb::s_tunable.source.kinds; }
float CPowerBombGun::damage() const { return CTunablePowerBomb::s_tunable.damage; }
uint32_t CPowerBombGun::kinds() const { return CTunablePowerBomb::s_tunable.source.kinds; }

bool CMissileBaseGun::can_fire() const {
    const auto* const items = dynamic_cast<const CInventoryComponent*>(m_entity->way(Way::kInventory));
    if (items && items->amount(m_left_item) <= 0) return false;
    return CGun::can_fire() && !m_actor.empty() && g_entity_store && g_entity_store->at_rest(m_actor) > 0;
}

float CMissileBaseGun::left() const {
    const CInventoryComponent* const items = items_of_player();
    return items ? items->amount(m_left_item) : 0;   // FIX (A): the original reads through null without one
}

float CMissileBaseGun::most() const {
    const CInventoryComponent* const items = items_of_player();
    return items ? items->amount(m_item) : 0;        // FIX (A): the same
}

bool CMissileBaseGun::fire(const FireKind&) {
    static const StringId kMovement("MOVEMENT");
    if (!can_fire()) return false;
    count_one();
    CEntity* const shot = make_entity(game_entities(), m_actor.c_str(), g_actor_classes ? g_actor_classes->find(m_actor) : nullptr, kFired);   // 0x001C8540
    if (!shot) return false;
    const Aimed its = aimed();
    shot->put_at(its.muzzle);
    shot->face(CMovementComponent::angles_along({its.direction.x, its.direction.y, 0}));
    auto* const flies = dynamic_cast<CWeaponMovement*>(shot->part(kMovement));
    if (!flies) return tell(), true;
    if (auto* const missile = dynamic_cast<CProjectileMovement*>(flies)) missile->m_gun = ObjectRef(this);   // vtable +0x100, 0x0036C4C0
    flies->way = its.direction;
    flies->set_shooter(m_entity);
    flies->m_hit.m_damage = damage();
    flies->m_hit.m_kinds = kinds();
    flies->m_hit.m6C = heat();
    flies->m_hit.m70 = 0;
    flies->m_added_speed = added_speed(*m_entity, its.direction, its.aims);
    if (auto* const missile = dynamic_cast<CProjectileMovement*>(flies); missile && ends_in_gun(*shot, *missile, its.muzzle, its.direction))
        game_entities().delete_later(*shot);
    if (auto* const missile = dynamic_cast<CProjectileMovement*>(flies)) missile->color_trail();
    tell();
    return true;
}

bool CMissileBaseGun::ends_in_gun(const CEntity& shot, CProjectileMovement& flies, const Vector3& muzzle, const Vector3& direction) const {
    static constexpr char kBounces[] = "bounce";      // it does in what is no wall: then it goes by itself
    bool looks = false;
    const float room = canonical(room_behind(m_entity, looks) + 15.0f);
    Vector3 from{canonical(muzzle.x - canonical(direction.x * room)), canonical(muzzle.y - canonical(direction.y * room)), canonical(muzzle.z - canonical(direction.z * room))};
    if (looks) {
        auto* const shapes = static_cast<CCollisionComponent*>(shot.way(Way::kCollision));
        if (!g_level_shapes || flies.m_collider_name.empty() || !shapes) return false;
        NearestTouch wall({muzzle.x, muzzle.y, 0});
        const Line back{{muzzle.x, muzzle.y}, {from.x, from.y}, {canonical(from.x - muzzle.x), canonical(from.y - muzzle.y)}};
        if (g_level_shapes->m_space.test_line(kGeneric | kHittableProp, back, &wall)) {
            const Vector3& at = wall.m_touch.m_contact.m_at;
            from = {canonical(at.x - direction.x), canonical(at.y - direction.y), canonical(at.z - direction.z)};
            if (Collider* const its = shapes->find(flies.m_collider_name)) {
                if (its->m_bounds_are_old) its->find_bounds();
                const float half = canonical(canonical(its->m_bounds.most.x - its->m_bounds.least.x) * 0.5f);
                from = {canonical(from.x + canonical(direction.x * half)), canonical(from.y + canonical(direction.y * half)), canonical(from.z + canonical(direction.z * half))};
            }
        }
    }
    return flies.hits(from, muzzle, looks, false) && shot.way(Way::kAnimation) && !plays_action(shot, kBounces);
}

// Her cannon is open while the gun fires, with the missile in it.
static void show_cannon(const CEntity& samus, const StringId& missile, bool open) {
    show_part_of(samus, missile, open);
    show_part_of(samus, open_part(), open);
    show_part_of(samus, shut_part(), !open);
}

void CMissileGun::put_away() {
    CGun::put_away();
    show_cannon(*m_entity, missile_part(), false);
}

void CMissileGun::show_taken(const CGunComponent& by) { CGun::show_taken(by), show_cannon(*m_entity, missile_part(), by.in_use() == this); }

void CMissileGun::step_in_use() { show_part_of(*m_entity, missile_part(), can_fire()); }

float CMissileGun::damage() const { return CTunableMissile::s_tunable.damage; }
uint32_t CMissileGun::kinds() const { return CTunableMissile::s_tunable.source.kinds; }
float CMissileGun::heat() const { return CTunableMissile::s_tunable.heat; }

// After the last one: what her Reserve Tank has, but no more than she can have.
float CMissileBaseGun::with_tank(float left, float in_tank, bool super_missiles) const {
    if (crt::gt_or_nan(left, 0) || !tank_helps(ReserveTank::kMissiles)) return left;
    const float most = this->most();
    show_missile_tank_used(super_missiles);
    empty_tank(ReserveTank::kMissiles);
    return most < in_tank ? most : in_tank;
}

void CMissileGun::count_one() {
    auto* const items = dynamic_cast<CInventoryComponent*>(m_entity->way(Way::kInventory));
    if (items) items->set(m_left_item, with_tank(items->amount(m_left_item) - 1, amount_in_tank(ReserveTank::kMissiles), false));   // FIX (A): the original reads through null without one
}

void CSuperMissileGun::put_away() {
    CGun::put_away();
    show_cannon(*m_entity, super_missile_part(), false);
}

void CSuperMissileGun::show_taken(const CGunComponent& by) { CGun::show_taken(by), show_cannon(*m_entity, super_missile_part(), by.in_use() == this); }

void CSuperMissileGun::step_in_use() { show_part_of(*m_entity, super_missile_part(), can_fire()); }

float CSuperMissileGun::damage() const { return CTunableSuperMissile::s_tunable.damage; }
uint32_t CSuperMissileGun::kinds() const { return CTunableSuperMissile::s_tunable.source.kinds; }
float CSuperMissileGun::heat() const { return CTunableSuperMissile::s_tunable.heat; }

void CSuperMissileGun::count_one() {
    auto* const items = dynamic_cast<CInventoryComponent*>(m_entity->way(Way::kInventory));
    if (!items) return;
    const float left = with_tank(items->amount(m_left_item) - 1, CTunableReserveTanks::s_tunable.super_missiles, true);
    items->set(m_left_item, left);
    auto* const guns = left == 0 ? dynamic_cast<CGunComponent*>(m_entity->way(Way::kGun)) : nullptr;
    if (guns) guns->leave_empty();
}

}  // namespace msr::game
