#include "game/world/grapple_beam.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/space.h"
#include "game/combat/guns.h"
#include "game/combat/shots.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/scene.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shared_effects.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/level_shapes.h"
#include "game/world/model_joint.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kPieceLength = 20.0f;
constexpr int32_t kHardlyApart = 0x3727C5AC;         // 1e-5, of a square

int32_t bits(float value) { return std::bit_cast<int32_t>(value); }   // the original compares some numbers so, which only differs for what isn't a number

Vector3 apart(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
float square(const Vector3& of) { return canonical(canonical(canonical(of.x * of.x) + canonical(of.y * of.y)) + canonical(of.z * of.z)); }
Vector3 along(const Vector3& way, float far) { return {canonical(way.x * far), canonical(way.y * far), canonical(way.z * far)}; }
Vector3 sum(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector2 flat(const Vector3& of) { return {of.x, of.y}; }
Line line(const Vector2& from, const Vector2& to) { return {from, to, {canonical(to.x - from.x), canonical(to.y - from.y)}}; }
float chance() { return canonical(static_cast<float>(crt::random() & 0x7FFF) * 0x1.0002p-15f); }   // 0 to 1

// The point of whoever a collider belongs to, or null.
CGrapplePointComponent* point_of(const Collider& touched) {
    return touched.m_whose == Whose::kEntitys && touched.m_part && touched.m_part->entity ? grapple_point_of(*touched.m_part->entity) : nullptr;
}

CFXComponent* effects_of(const CEntity* entity) { return entity ? dynamic_cast<CFXComponent*>(entity->way(Way::kFX)) : nullptr; }

SceneLayer* world_layer() { return g_frame_drawing && has_pass(kPassWorld) ? g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer : nullptr; }

}  // namespace

constinit CClass CCharClassGrappleBeamComponent::s_class = a_class<CCharClassGrappleBeamComponent, CCharClassWeaponMovement>("CCharClassGrappleBeamComponent");
constinit CClass CGrappleBeamComponent::s_class = a_class<CGrappleBeamComponent, CWeaponMovement>("CGrappleBeamComponent");

void CCharClassGrappleBeamComponent::declare(Declare<CCharClassGrappleBeamComponent>& d) { d.field<&CCharClassGrappleBeamComponent::m_damage>("m_fDamage", 0.0f); }

void CGrappleBeamComponent::declare(Declare<CGrappleBeamComponent>& d) {
    using C = CGrappleBeamComponent;
    d.field<&C::m_first_effect>("m_sIniFXId", "inigrapplebeam");
    d.field<&C::m_end_effect>("m_sEndFXId", "end");
}

CGrappleBeamComponent::CGrappleBeamComponent() {
    const float most = canonical(20.0f + canonical(CTunableGrappleBeamComponent::s_tunable.max_length * 0.05f));
    m_pieces.resize(static_cast<uint32_t>(most));
    make_piece();
}

// FIX (A): the scene may have gone first, which the original's never does.
CGrappleBeamComponent::~CGrappleBeamComponent() {
    drop_pieces();
    if (g_frame_drawing) delete_held(m_piece, kPassWorld);
    else delete m_piece;
}

void CGrappleBeamComponent::drop_pieces() {
    SceneLayer* const layer = world_layer();
    for (PoolItem*& piece : m_pieces) {
        if (piece && layer) drop_large_item(*layer, *piece);
        else if (piece && g_large_items) g_large_items->give_back(*piece);
        piece = nullptr;
    }
}

// It isn't shown itself: it stands in the scene for the places in the large pool that are drawn with it.
void CGrappleBeamComponent::make_piece() {
    static const StringId kModel("actors/weapons/grapplebeam/models/grapplelightning_1.bcmdl"), kTextures("actors/weapons/grapplebeam/models/textures/");
    if (m_piece || !g_frame_drawing || !has_pass(kPassWorld)) return;   // FIX (A): the original goes on without a scene, and reads through null
    m_piece = make_held_model(kModel, kTextures);
    if (!m_piece) return;                            // FIX (A): the same without the model
    put_in_pass(m_piece->m_marks, m_piece->m_object, kPassWorld);
    m_piece->set_shown(false);
    m_piece->m_object.m_item->set_in_pool(true);
}

void CGrappleBeamComponent::pre_begin_play() { want(State::kRests); }
void CGrappleBeamComponent::turned_off() { show(false); }

void CGrappleBeamComponent::want(State to) {
    m_wanted = to;
    if (!m_steps) change();
}

// What the new state asks for as it begins is lost while a state steps.
void CGrappleBeamComponent::change() {
    const State to = m_wanted;
    if (to != State::kNone && to != m_state) {
        ends(m_state);
        m_state = to;
        begins(to);
    }
    m_wanted = State::kNone;
}

void CGrappleBeamComponent::step_states(float delta) {
    m_steps = true;
    for (int32_t changes = 0; changes < 10 && m_state != State::kUnset; ++changes) {
        switch (m_state) {
            case State::kFliesOut: fly_out(delta); break;
            case State::kHolds: hold(delta); break;
            case State::kComesBack: fly_back(delta); break;
            default: break;
        }
        if (m_wanted == State::kNone) break;
        change();
    }
    m_steps = false;
}

void CGrappleBeamComponent::begins(State now) {
    switch (now) {
        case State::kRests:
            drop_held();
            show(false);
            if (m_gun) m_gun->beam_rests();
            break;
        case State::kFliesOut:
            start_at_muzzle();
            m_length = m_seen_length = 0;
            show(true);
            m_has_met = false;
            m_met.clear();
            look_behind();
            break;
        case State::kHolds:
            m_held_for = 0;
            m_lets_go = false;
            if (m_gun) m_gun->beam_holds();
            break;
        case State::kComesBack: m_length = m_seen_length; break;
        default: break;
    }
}

void CGrappleBeamComponent::ends(State before) {
    if (before == State::kHolds) drop_held();
}

void CGrappleBeamComponent::drop_held() {
    if (CGrapplePointComponent* const its = held()) its->let_go();
    m_held.clear();
}

void CGrappleBeamComponent::fly() {
    if (may_fly()) want(State::kFliesOut);
}

void CGrappleBeamComponent::button_let_go() {
    if (m_state == State::kFliesOut) want(State::kComesBack);
    else if (m_state == State::kHolds) m_lets_go = true;
}

void CGrappleBeamComponent::let_go() {
    m_lets_go = false;
    if (m_state == State::kHolds) want(State::kComesBack);
}

void CGrappleBeamComponent::come_back() {
    m_lets_go = m_has_met = false;
    if (m_state == State::kHolds || m_state == State::kFliesOut) want(State::kComesBack);
}

void CGrappleBeamComponent::step(float delta) {
    CWeaponMovement::step(delta);
    start_at_muzzle();
    step_states(delta);
    if ((m_wanted == State::kNone ? m_state : m_wanted) != State::kRests) draw();
}

void CGrappleBeamComponent::start_at_muzzle() {
    if (!m_gun) return;                              // FIX (A): the original reads through null
    const auto its = m_gun->aimed();
    entity->place.put_at(its.muzzle);
    entity->was_placed = true;
    way = its.direction;
}

void CGrappleBeamComponent::reach_to(const Vector3& at) {
    const Vector3 to = apart(at, entity->place.place());
    const float squared = square(to);
    if (bits(squared) <= kHardlyApart) return;
    m_length = m_seen_length = canonical(std::sqrt(squared));
    way = along(to, canonical(1.0f / m_length));
}

Vector3 CGrappleBeamComponent::end_at(float length) const { return sum(entity->place.place(), along(way, length)); }

void CGrappleBeamComponent::look_behind() {
    if (!g_level_shapes) return;
    bool looks = false;
    float room = room_behind(m_samus.get(), looks);
    const Vector3 muzzle = entity->place.place();
    Vector3 back = apart(muzzle, along(way, room));
    if (looks) {
        NearestTouch wall(muzzle);
        if (g_level_shapes->m_space.test_line(kGeneric | kHittableProp, line(flat(muzzle), flat(back)), &wall)) {
            const Contact& its = wall.m_touch.m_contact;
            back.x = its.m_at.x, back.y = its.m_at.y;
            room = canonical(its.m_share * room);
        }
    }
    look(back, muzzle, room, room, false);
}

// FIX (A), in the next two: a touch without a collider is passed over, where the original reads through null.
void CGrappleBeamComponent::look(const Vector3& from, const Vector3& to, float far, float most, bool flies) {
    static const StringId kHelper("swingpointhelper");
    constexpr uint32_t kFacesDown = 0xBF666666;      // -0.9
    constexpr float kAsNear = 40.0f;
    const Vector3 way_there = apart(to, from);
    NearestTouches all(from);
    bool swings = false;
    if (g_level_shapes && g_level_shapes->m_space.test_line(kGeneric | kPlayerCollisions | kHittableEnemy | kHittableProp | kHittableEnemyNoAutoaim, line(flat(from), flat(to)), &all)) {
        const float share = canonical(far / most), near = canonical(all.m_touches[0].m_contact.m_share + canonical(kAsNear / most));
        // The first that counts: a point to swing from, if it is hardly farther than what comes before it, else what is before it.
        Touch first;
        bool has_met = false, is_unmet = false, is_point = false;
        for (uint32_t i = 0; i < all.m_count; ++i) {
            Touch touch = all.m_touches[i];
            const Collider* const its = touch.m_collider.get();
            if (!its) continue;
            if (its->m_shape && its->m_shape->kind() == ShapeKind::kPolygons) touch.m_contact.m_at.z = from.z;
            const CGrapplePointComponent* point = point_of(*its);
            if (point && point->kind() != GrappleKind::kSwing) point = nullptr;
            const Near what = !point ? Near::kNone : its->m_part->kind_of(*its) == kHelper ? Near::kHelper : Near::kPoint;
            bool goes_on = false, asks = what != Near::kNone;
            if (!crt::gt_or_nan(touch.m_contact.m_share, share)) {
                goes_on = what == Near::kHelper || (what == Near::kNone && std::bit_cast<uint32_t>(touch.m_contact.m_normal.y) > kFacesDown);
                const auto take = [&](bool as_point) { first = touch, is_unmet = true, is_point |= as_point; };
                if (what == Near::kHelper) {
                } else if (first.m_collider) {
                    if (what == Near::kPoint && canonical(first.m_contact.m_share + near) >= touch.m_contact.m_share) take(true);
                } else if (what == Near::kPoint) {
                    take(true);
                } else if (goes_on || swings) {
                    take(false);
                } else if (meet(way_there, touch)) {
                    first = touch, is_unmet = false, has_met = true;
                } else {
                    goes_on = true;
                }
            }
            if (asks && swings_to(touch, what, point)) swings = true;
            if (!goes_on) break;
        }
        if (is_unmet && !(swings && !is_point)) {
            if (swings) {
                first.m_contact.m_normal = {0, -1, 0};
                first.m_contact.m_says |= Contact::kNormal;
            }
            has_met = meet(way_there, first);
        } else if (is_unmet) {
            has_met = true;
        }
        if (has_met && first.m_collider) m_seen_length = canonical(std::sqrt(square(apart(entity->place.place(), first.m_contact.m_at))));
    }
    if (flies && !swings && m_length >= most) m_has_met = true;
}

// Unlike the other beams' guns its own makes no sound at a wall or a block.
bool CGrappleBeamComponent::meet(const Vector3&, const Touch& touch) {
    static const StringId kEffect("actors/weapons/grapplebeam/fx/grappleimpact.bcptl");
    const Collider* const its = touch.m_collider.get();
    if (!its) return false;
    bool ends = true, shows = true;
    if (its->m_whose == Whose::kLevels) {
        m_has_met = true;
    } else if (its->m_whose == Whose::kBlocks) {
        hit_block_of(touch);
        m_has_met = true;
    } else if (its->m_whose == Whose::kEntitys && its->m_part && its->m_part->entity) {
        if (CGrapplePointComponent* const point = point_of(*its)) {
            take_hold(touch, *point);
            shows = (m_wanted == State::kNone ? m_state : m_wanted) != State::kHolds;
        } else {
            const Passes passes = hit_whom(touch, *its->m_part->entity);
            if (passes == Passes::kNo) m_has_met = true;
            ends = passes != Passes::kYes;
        }
    }
    if (ends && shows) shared_effects().fire(kEffect, touch.m_contact.m_at, {0, 0, canonical(chance() * 0x1.921fb6p+2f)}, entity->drift_factor, {1, 1, 1});
    return ends;
}

void CGrappleBeamComponent::take_hold(const Touch& touch, CGrapplePointComponent& point) {
    if (can_take_hold(entity->place.place(), touch, point, kAnyGrappleKind)) {
        reach_to(point.where_held());
        if (!is_shut_off(false)) {
            hang_on(point);
            return want(State::kHolds);
        }
    }
    m_has_met = true;
}

void CGrappleBeamComponent::hang_on(CGrapplePointComponent& point) {
    m_held = ObjectRef(&point);
    point.taken_by(*this);
}

// The line goes on behind her muzzle until it is level with her, so that a wall that her gun reaches through counts.
bool CGrappleBeamComponent::is_shut_off(bool anew) {
    constexpr int32_t kNear = 0x43160000;            // 150
    constexpr float kHardly = 0.001f;
    if (bits(m_length) <= kNear) return false;
    if (anew) start_at_muzzle();
    const CEntity* const samus = m_samus.get();
    if (!g_level_shapes || !samus) return false;     // FIX (A): the original reads through null
    const Vector3 at = entity->place.place(), end = end_at(m_length), hers = samus->place.place();
    const Vector2 back{canonical(at.x - end.x), canonical(at.y - end.y)}, to_her{canonical(hers.x - at.x), canonical(hers.y - at.y)};
    const auto part = [](float of, float all) { return crt::gt_or_nan(canonical(all - kHardly), 0) || !(canonical(all + kHardly) >= 0) ? canonical(of / all) : 0.0f; };
    float share = part(to_her.x, back.x);
    const float other = part(to_her.y, back.y);
    if (!(std::fabs(back.x) > std::fabs(back.y)) && !(0 < share && share < other)) share = other;
    const Vector2 start{canonical(at.x + canonical(back.x * share)), canonical(at.y + canonical(back.y * share))};
    NearestTouch wall({at.x, at.y, 0});
    if (!g_level_shapes->m_space.test_line(kGeneric | kHittableProp, line(flat(end), start), &wall)) return false;
    const Collider* const its = wall.m_touch.m_collider.get();
    return !its || !point_of(*its);
}

bool CGrappleBeamComponent::stays_held() const {
    const CEntity* const samus = m_samus.get();
    if (!samus) return false;                        // FIX (A): the original reads through null
    if (action_has(*samus, "Ignore Grapple Abort")) return true;
    const auto* const moves = dynamic_cast<const CSamusMovement*>(samus->way(Way::kSamusMovement));
    return moves && moves->is_blocked_at(samus->place.place(), moves->stopping, nullptr);
}

// She aims where the beam goes as each of its steps begins, so the two ways are the same here, and it always comes back.
void CGrappleBeamComponent::let_go_if_asked() {
    constexpr int32_t kUpward = 0x3E99999A;          // 0.3
    if (!m_lets_go || stays_held()) return;
    const float aims_y = m_gun ? m_gun->aimed().direction.y : way.y;
    if (kUpward > bits(aims_y) && bits(way.y) > kUpward) return want(State::kRests);
    let_go();
}

void CGrappleBeamComponent::fly_out(float delta) {
    const CTunableGrappleBeamComponent& numbers = CTunableGrappleBeamComponent::s_tunable;
    if (const CEntity* const samus = m_samus.get(); samus && action_has(*samus, "Cant Fire")) return want(State::kRests);
    if (m_has_met) {
        m_has_met = false;
        return want(State::kComesBack);
    }
    m_length = canonical(m_length + canonical(delta * numbers.advance_speed));
    if (numbers.max_length < m_length) m_length = numbers.max_length;
    m_seen_length = m_length;
    look_behind();
    look(entity->place.place(), end_at(numbers.max_length), m_length, numbers.max_length, true);
}

// A block that she pulls off lets go of her too as she falls.
void CGrappleBeamComponent::hold(float delta) {
    m_held_for = canonical(m_held_for + delta);
    let_go_if_asked();
    const CGrapplePointComponent* const its = held();
    if (its) reach_to(its->where_held());
    if (!its || !crt::gt_or_nan(m_length, 0)) return;   // FIX (A): without one the original reads through null
    const GrappleKind kind = its->kind();
    if (!is_shut_off(false)) {
        const CEntity* const samus = m_samus.get();
        const auto* const moves = samus ? dynamic_cast<const CMovementComponent*>(samus->way(Way::kMovement)) : nullptr;
        if (kind != GrappleKind::kPullOff || !moves || !(canonical(moves->speed.y + 0.001f) < 0)) return;
    }
    if (!stays_held()) let_go();
}

void CGrappleBeamComponent::fly_back(float delta) {
    m_length = m_seen_length = canonical(m_length - canonical(delta * CTunableGrappleBeamComponent::s_tunable.retract_speed));
    if (m_length <= 0) want(State::kRests);
}

// FIX (A): without a movement or an input part of hers the original reads through null, or takes the stick as let go.
bool CGrappleBeamComponent::swings_to(const Touch& touch, Near what, const CGrapplePointComponent* point) const {
    constexpr int32_t kStands = 0x34000000, kFast = 0x41200000;   // 2 to the -23rd; 10
    const CEntity* const samus = m_samus.get();
    const Vector3 at = entity->place.place();
    if (what == Near::kNone || !point || !samus || !(touch.m_contact.m_normal.y < 0) || !(at.y >= 0)) return false;   // below the level's zero it never does, as in the original
    const Vector3 there = point->entity->place.place();
    const Vector2 to{canonical(there.x - at.x), canonical(there.y - at.y)};
    if (!(canonical(canonical(touch.m_contact.m_at.x - at.x) * to.x) >= 0)) return false;
    const auto* const moves = dynamic_cast<const CSamusMovement*>(samus->way(Way::kSamusMovement));
    if (!moves) return false;
    const Vector3& speed = moves->real_speed;
    if (bits(canonical(canonical(speed.x * speed.x) + canonical(speed.y * speed.y))) <= kStands) return false;
    const auto* const stick = dynamic_cast<const CInputComponent*>(samus->way(Way::kInput));
    const Vector2 pushed = stick ? Vector2{stick->m_x, stick->m_y} : Vector2{0, 0};
    const auto aside = [this](float x, float y) { return canonical(canonical(x * -way.y) + canonical(y * way.x)); };   // of the beam's way
    const float point_aside = aside(to.x, to.y), moves_aside = aside(speed.x, speed.y), pushed_aside = aside(pushed.x, pushed.y);
    if (canonical(point_aside * moves_aside) > 0 && kFast <= bits(std::fabs(moves_aside))) return true;
    if (canonical(pushed_aside * point_aside) > 0) return true;
    const float length = canonical(std::sqrt(canonical(canonical(to.x * to.x) + canonical(to.y * to.y))));
    const float ahead = length == 0 ? to.x : canonical(to.x * canonical(1.0f / length));
    return 0 < canonical(pushed.x * ahead);
}

void CGrappleBeamComponent::show(bool on) {
    if (!on) drop_pieces();
    const CEntity* const samus = m_samus.get();
    if (!samus) return;
    if (CFXComponent* const hers = effects_of(samus)) hers->enable(m_first_effect, on, false);   // FIX (A), here and below: the original reads through null
    if (CFXComponent* const its = effects_of(entity)) its->enable(m_end_effect, on, false);
}

// One behind the other from her cannon to its end, each turned and as large as chance has it.
std::vector<Matrix> CGrappleBeamComponent::places_of_pieces() const {
    static const StringId kMuzzle("DC_FXMuzzle");
    Vector3 at{0, 0, 0};
    if (const CEntity* const samus = m_samus.get()) place_of_joint(*samus, kMuzzle, &at);
    const Vector3 to = apart(end_at(m_seen_length), at);
    const Vector3 one = along(to, canonical(1.0f / canonical(canonical(std::sqrt(square(to))) + 0x1.a36e2ep-14f)));
    const Vector3 next = along(one, kPieceLength);
    at = sum(at, along(next, 0.5f));
    std::vector<Matrix> all(std::min(static_cast<uint32_t>(m_pieces.size()), crt::to_u32(canonical(m_seen_length * 0.05f))));
    for (Matrix& place : all) {
        at = sum(at, next);
        const float turn = canonical(chance() * 0x1.91eb86p+2f);
        const float size = canonical(canonical(0x1.99999ap-1f + canonical(chance() * 0x1.99999cp-2f)) * m_piece_size);
        place = place_turn_and_scale(at, {turn, 0, crt::f32_atan2(one.y, one.x)}, {size, size, size});
    }
    return all;
}

// The pieces are placed anew in each step.
void CGrappleBeamComponent::draw() {
    const std::vector<Matrix> places = places_of_pieces();
    SceneLayer* const layer = world_layer();
    for (size_t i = 0; i < m_pieces.size(); ++i) {
        PoolItem*& piece = m_pieces[i];
        if (i >= places.size()) {
            if (piece) g_large_items->turn(*piece, false);
        } else if (piece) {
            LargeItemPool::move(*piece, places[i]);
            g_large_items->turn(*piece, true);
        } else if (m_piece && layer) {
            piece = add_large_item(*layer, *m_piece->m_object.m_item, places[i], true);
        }
    }
    CFXComponent* const its = effects_of(entity);
    if (HeldEffect* const last = its ? its->effect(m_end_effect) : nullptr) last->set_place(end_at(m_seen_length));   // FIX (A): the original reads through null
}

}  // namespace msr::game
