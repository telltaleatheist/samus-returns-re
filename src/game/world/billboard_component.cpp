#include "game/world/billboard_component.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/random.h"
#include "game/collision/shape.h"
#include "game/combat/hit.h"
#include "game/data/file_reader.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/sound/game_sounds.h"
#include "game/world/billboard_group.h"
#include "game/world/billboard_parts.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassBillboardComponent::s_class = a_class<CCharClassBillboardComponent, CCharClassComponent>("CCharClassBillboardComponent");
constinit CClass CBillboardComponent::s_class = a_class<CBillboardComponent, CComponent>("CBillboardComponent");

namespace {

uint32_t one_of(size_t count) { return count ? static_cast<uint32_t>(crt::divide(crt::random() & 0x7FFF, static_cast<int32_t>(count)).remainder) : 0; }

void show(PooledPicture& picture, const PictureStrip* strip) {
    if (!strip) return;
    picture.m_next_strip = strip;
    picture.start_strip(strip, one_of(strip->m_count));
}

void move(MovementPlayer& moves, const PictureMovement* movement) {
    if (!movement) return;
    moves.m_next = movement;
    moves.start(-1.0f, movement, one_of(movement->m_places.size()), 0);
}

int32_t drawn_size(const CCharClassBillboardComponent& its) {
    const int32_t past = its.m_most + 1;
    return its.m_least == past ? past : its.m_least + crt::divide(crt::random() & 0x7FFF, past - its.m_least).remainder;
}

// @ 0x005CE228, 0x005CE23C
float distance_to_box(const Vector2& least, const Vector2& most, const Vector2& from) {
    constexpr float kNone = 0.001f;
    const auto held = [](float x, float low, float high) { return x > high ? high : x < low ? low : x; };
    const Vector2 at{held(from.x, least.x, most.x), held(from.y, least.y, most.y)};
    if (from.x >= canonical(at.x - kNone) && from.x <= canonical(at.x + kNone) && from.y >= canonical(at.y - kNone) && from.y <= canonical(at.y + kNone)) return 0;
    const float x = canonical(at.x - from.x), y = canonical(at.y - from.y);
    return canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y))));
}

sound::SoundId begin_loop(const StringId& file, float fade_in) {
    if (file.empty()) return 0;
    sound::Effect what;
    what.file = file, what.fade_in = fade_in, what.repeats = true;
    return begin_sound(what);
}

}  // namespace

void CCharClassBillboardComponent::declare(Declare<CCharClassBillboardComponent>& d) {
    using C = CCharClassBillboardComponent;
    d.property<&C::m_groups>("m_iNumGroups", 1);
    d.property<&C::m_group_radius>("m_fGroupRadius", 10.0f);
    d.property<&C::m_least>("m_iMinNumBillboards", 1);
    d.property<&C::m_most>("m_iMaxNumBillboards", 1);
    d.property<&C::m_radius>("m_fBillboardRadius", 10.0f);
    d.field<&C::m_texture>("m_sPath", "");
    d.property<&C::m_columns>("m_iTextureWidth", 1);
    d.property<&C::m_rows>("m_iTextureHeight", 1);
    d.property<&C::m_color>("m_vInitialColor", {1, 1, 1});
    d.property<&C::m_any_brightness>("m_fUniformColorOffset", 0.0f);
    d.property<&C::m_any_color>("m_vColorOffset", {0, 0, 0});
    d.property<&C::m_alpha>("m_fInitialAlpha", 1.0f);
    d.property<&C::m_any_alpha>("m_fAlphaOffset", 0.0f);
    d.field<&C::m_strip>("m_sBillboardDefaultLoop", "relax");
    d.field<&C::m_movement>("m_sBillboardMotionDefaultLoop", "");
    d.field<&C::m_group_movement>("m_sGroupMotionDefaultLoop", "");
    d.field<&C::m_turned>("m_bUseRotation", false);
    d.property<&C::m_movement_factor>("m_fBillboardMotionDefaultScale", 0.0f);
    d.property<&C::m_group_movement_factor>("m_fGroupMotionDefaultScale", 0.0f);
    d.field<&C::m_loop_of_many>("m_sSoundLoopLot", "");
    d.field<&C::m_loop_of_few>("m_sSoundLoopLit", "");
    d.field<&C::m_many>("m_fSoundLoopLotAmountPct", 0.2f);
    d.field<&C::m_loop_near>("m_fSoundLoopAttMinDist", 500.0f);
    d.field<&C::m_loop_far>("m_fSoundLoopAttMaxDist", 1500.0f);
    d.field<&C::m_impact>("m_sSoundImpactBase", "");
    d.field<&C::m_impacts>("m_iSoundImpactCount", 4);
    d.field<&C::m_impact_near>("m_fSoundImpactRadiusMinAtt", 500.0f);
    d.field<&C::m_impact_far>("m_fSoundImpactRadiusMaxAtt", 2000.0f);
}

void CCharClassBillboardComponent::read_settings(data::FileReader& from) {
    CCharClassComponent::read_settings(from);
    m_strips = StringId(from.text());
    const auto strips = from.take<int32_t>();
    for (int32_t i = 0; i < strips && from.good(); ++i) {
        PictureStrip strip;
        strip.m_name = StringId(from.text());
        strip.m_count = from.take<uint32_t>(), strip.m_column = from.take<uint32_t>(), strip.m_row = from.take<uint32_t>();
        strip.m_loops = from.flag();
        strip.m_across = from.take<int32_t>(), strip.m_up = from.take<int32_t>(), strip.m_speed = from.take<float>();
        if (from.good()) picture_pool().add_strip(m_strips, strip);
    }
    from.text();
    m_movements = m_strips;
    const auto movements = from.take<int32_t>();
    for (int32_t i = 0; i < movements && from.good(); ++i) {
        PictureMovement movement;
        movement.m_name = StringId(from.text());
        movement.m_loops = from.flag();
        const auto places = from.take<int32_t>();
        for (int32_t each = 0; each < places && from.good(); ++each) {
            const float x = from.take<float>(), y = from.take<float>(), z = from.take<float>();
            movement.m_places.push_back({x, y, z});
        }
        if (from.good()) picture_pool().add_movement(m_movements, movement);
    }
}

void BillboardGroup::reset() {
    m_shown = false;
    m_index = -1;
    m_entity = nullptr;
    m_place = {0, 0, 0};
    m_turn = 0;
    m_moves.reset();
    m_shift = m_moves.m_shift;
    for (PooledPicture* const each : m_pictures) each->reset();
    m_pictures.clear();
}

void BillboardGroup::set_place(const Vector3& to) {
    if (!m_entity) {
        m_place = to;
        return;
    }
    const Vector3 from = m_entity->place.place();
    m_place = {canonical(to.x - from.x), canonical(to.y - from.y), canonical(to.z - from.z)};
}

void BillboardGroup::step(float delta) {
    m_moves.step(delta, -1.0f, false, [](const PictureMovement&) { return false; });
    m_shift = m_moves.m_shift;
    for (PooledPicture* const each : m_pictures) each->step(delta);
}

void BillboardGroup::go_along(const PictureMovement* movement) { move(m_moves, movement); }

void BillboardGroup::begin(const std::vector<StringId>& strips, const std::vector<StringId>& movements, const CCharClassBillboardComponent& its) {
    if (!strips.empty()) {
        uint32_t at = one_of(strips.size());
        for (PooledPicture* const each : m_pictures) {
            show(*each, picture_pool().strip(its.m_strips, strips[at]));
            if (++at >= strips.size()) at = 0;
        }
    }
    if (!movements.empty()) {
        uint32_t at = one_of(movements.size());
        for (PooledPicture* const each : m_pictures) {
            move(each->m_moves, picture_pool().movement(its.m_movements, movements[at]));
            if (++at >= movements.size()) at = 0;
        }
    }
}

CBillboardComponent::CBillboardComponent() = default;

CBillboardComponent::~CBillboardComponent() {
    if (m_pool_group != -1) picture_pool().drop(m_pool_group);
}

const CCharClassBillboardComponent* CBillboardComponent::own() const { return dynamic_cast<const CCharClassBillboardComponent*>(settings); }

PictureGroup* CBillboardComponent::pictures() const { return picture_pool().group(m_pool_group); }

BillboardGroup* CBillboardComponent::group(int32_t which) { return which >= 0 && static_cast<size_t>(which) < m_groups.size() ? &m_groups[static_cast<size_t>(which)] : nullptr; }

void CBillboardComponent::pre_begin_play() {
    const CCharClassBillboardComponent* const its = own();
    if (!its || its->m_groups <= 0 || its->m_least <= 0 || its->m_least > its->m_most || its->m_texture.empty() || its->m_columns <= 0 || its->m_rows <= 0) return;
    m_groups.clear();
    m_groups.resize(static_cast<size_t>(its->m_groups));
    if (auto* const colliders = dynamic_cast<CBillboardCollisionComponent*>(entity->way(Way::kCollision))) {
        for (int32_t i = 0; i < its->m_groups; ++i) {
            const StringId name(("group" + std::to_string(i)).c_str());
            colliders->add(name, name, kHittableEnemyNoAutoaim | kDamage, "CIRCLE", true);
            const Collider* const made = colliders->find(name);
            if (made && made->m_shape && made->m_shape->kind() == ShapeKind::kCircle) {
                auto& circle = static_cast<CircleShape&>(*made->m_shape);
                circle.m_middle = {0, 0}, circle.m_radius = its->m_group_radius;
            }
        }
    }
    PictureGroupSettings of_all;
    of_all.m_count = static_cast<uint32_t>(its->m_groups * its->m_most);
    of_all.m_columns = static_cast<uint32_t>(its->m_columns), of_all.m_rows = static_cast<uint32_t>(its->m_rows);
    of_all.m_turned = its->m_turned;
    const float color[4] = {its->m_color.x, its->m_color.y, its->m_color.z, its->m_alpha}, any[4] = {its->m_any_color.x, its->m_any_color.y, its->m_any_color.z, its->m_any_alpha};
    std::copy(color, color + 4, of_all.m_color);
    std::copy(any, any + 4, of_all.m_any_color);
    of_all.m_any_brightness = its->m_any_brightness;
    of_all.m_on = false;                             // the pool leaves their steps to this part
    m_pool_group = picture_pool().add(its->m_texture, of_all);
}

// FIX (A): one that made no groups has none to reset, or to turn on; the original goes on through null.
void CBillboardComponent::renew() {
    CComponent::renew();
    for (BillboardGroup& each : m_groups) each.reset();
    if (PictureGroup* const all = pictures()) {
        if (all->m_held) all->m_held->m_object.set_on(false);
        for (PooledPicture& each : all->m_pictures) each.reset();   // 0x003A80B0
    }
    m_shown_before = 0xFFFFFFFF;
}

void CBillboardComponent::put_away() {
    if (PictureGroup* const all = pictures(); all && all->m_held) all->m_held->m_object.set_on(false);
    m_shown_before = 0xFFFFFFFF;
    if (sound_is_heard(m_loop)) stop_sound(m_loop);
    m_loop = 0;
}

void CBillboardComponent::turned_on() {
    const CCharClassBillboardComponent* const its = own();
    if (!its) return;
    PicturePool& pool = picture_pool();
    for (size_t i = 0; i < m_groups.size(); ++i) {
        BillboardGroup& each = m_groups[i];
        each.m_index = static_cast<int32_t>(i), each.m_entity = entity, each.m_scale = 1.0f;
        each.m_shown = true;
        each.m_place = {0, 0, 0};
        each.m_moves.m_usual_factor = its->m_group_movement_factor;
        if (!its->m_group_movement.empty()) each.go_along(pool.movement(its->m_movements, its->m_group_movement));
    }
    PictureGroup* const all = pictures();
    if (!all) return;
    all->m_strip_ended = [this](PooledPicture& picture, const PictureStrip& strip) { return m_strip_ended && m_strip_ended(picture, strip); };
    all->m_movement_ended = [](PooledPicture&, const PictureMovement&) { return false; };
    size_t which = 0;
    int32_t left = drawn_size(*its);
    for (PooledPicture& each : all->m_pictures) {
        BillboardGroup* const its_group = which < m_groups.size() ? &m_groups[which] : nullptr;
        each.m_carrier = its_group;
        each.m_shown = its_group != nullptr;
        if (!its_group) continue;
        its_group->m_pictures.push_back(&each);
        if (--left == 0) ++which, left = drawn_size(*its);
        each.m_place = {0, 0, 0};
        if (!its->m_strip.empty()) show(each, pool.strip(its->m_strips, its->m_strip));
        each.m_moves.m_usual_factor = its->m_group_movement_factor;   // the groups', not m_movement_factor
        if (!its->m_movement.empty()) move(each.m_moves, pool.movement(its->m_movements, its->m_movement));
    }
}

void CBillboardComponent::turned_off() {
    PictureGroup* const all = pictures();
    const CCharClassBillboardComponent* const its = own();
    if (!all || !its) return;
    all->m_strip_ended = nullptr, all->m_movement_ended = nullptr;
    if (all->m_held) all->m_held->m_object.set_on(false);
    if (its->m_least != its->m_most + 1) crt::random();
}

bool CBillboardComponent::is_out_of_view() const {
    const PictureGroup* const all = pictures();
    return all && all->m_held && !all->m_held->m_object.m_seen;
}

void CBillboardComponent::step(float delta) {
    CComponent::step(delta);
    PictureGroup* const all = pictures();
    if (!all || !all->m_held) return;
    for (BillboardGroup& each : m_groups) each.step(delta);
    all->m_held->give(all->m_drawn.data(), static_cast<uint32_t>(all->m_drawn.size()));
    all->m_held->m_object.set_on(true);
    const CEntity* const player = game_entities().m_player.get();
    if (!player) return;
    uint32_t shown = 0, count = 0;
    find_bounds(&shown, &count);
    sound(shown, count, *player);
}

void CBillboardComponent::find_bounds(uint32_t* shown, uint32_t* all) {
    const float radius = own()->m_radius;
    m_least = m_most = {0, 0};
    for (const BillboardGroup& group : m_groups) {
        *all += static_cast<uint32_t>(group.m_pictures.size());
        for (const PooledPicture* const each : group.m_pictures) {
            if (!each->is_shown()) continue;
            ++*shown;
            const Vector3 at = each->place();
            if (m_most.x <= m_least.x || m_most.y <= m_least.y) {
                m_least = {canonical(m_least.x + at.x), canonical(m_least.y + at.y)};
                m_most = {canonical(m_most.x + at.x), canonical(m_most.y + at.y)};
            }
            for (const Vector2 to : {Vector2{canonical(at.x + radius), canonical(at.y + radius)}, Vector2{canonical(at.x - radius), canonical(at.y - radius)}}) {
                m_least = {to.x <= m_least.x ? to.x : m_least.x, to.y <= m_least.y ? to.y : m_least.y};
                m_most = {to.x < m_most.x ? m_most.x : to.x, to.y < m_most.y ? m_most.y : to.y};
            }
        }
    }
    const Vector2 middle{canonical(canonical(m_least.x + m_most.x) * 0.5f), canonical(canonical(m_least.y + m_most.y) * 0.5f)};
    m_bounds.set_center({middle.x, middle.y, 0});
    const float x = canonical(m_most.x - middle.x), y = canonical(m_most.y - middle.y);
    m_bounds.set_radius(canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y)))));
    if (PictureGroup* const pictured = pictures(); pictured && pictured->m_held) {   // 0x00580B94
        Bounds& to = pictured->m_held->m_object.m_bounds;
        to.set_center(m_bounds.m_center);
        to.set_radius(m_bounds.m_radius);
    }
}

void CBillboardComponent::sound(uint32_t shown, uint32_t all, const CEntity& player) {
    if (shown == 0) {
        if (sound_is_heard(m_loop)) stop_sound(m_loop), m_loop = 0;
        return;
    }
    const CCharClassBillboardComponent& its = *own();
    const auto share = [all](uint32_t of) { return canonical(static_cast<float>(of) / static_cast<float>(all)); };
    const bool many = its.m_many < share(shown), were_many = its.m_many < share(m_shown_before);
    if (!sound_is_heard(m_loop)) {
        if (const StringId& file = many ? its.m_loop_of_many : its.m_loop_of_few; !file.empty()) m_loop = begin_loop(file, 0);
    } else if (were_many && !many) {
        fade_sound_out(m_loop, 0.2f);
        m_loop = begin_loop(its.m_loop_of_few, 0.2f);
    }
    if (sound_is_heard(m_loop)) {
        const Vector3 at = player.place.place();
        const float far = distance_to_box(m_least, m_most, {at.x, at.y});
        float loudness = 1.0f;
        if (its.m_loop_near <= far) {
            const float range = canonical(its.m_loop_far - its.m_loop_near), past = canonical(far - its.m_loop_near);
            const float held = !(past > 0) ? 0 : past < range ? past : range;
            loudness = canonical(1.0f - canonical(held / range));
        }
        set_sound_loudness(m_loop, loudness);
    }
    m_shown_before = shown;
}

// The number is from 0 on, one less than those of the files: their last is never heard, and the first that is asked for isn't there.
HitResult CBillboardComponent::hit(int32_t which, Hit& hit) {
    BillboardGroup* const met = group(which);
    if (!m_hit || !met || !met->m_shown) return HitResult::kNothing;
    const HitResult result = m_hit(*met, hit);
    const CCharClassBillboardComponent& its = *own();
    if ((result == HitResult::kHurt || result == HitResult{0xB}) && !its.m_impact.empty()) {
        sound::Effect what;
        what.file = StringId((its.m_impact.c_str() + std::to_string(one_of(static_cast<size_t>(its.m_impacts))) + ".wav").c_str());
        begin_sound_at(what, hit.m_contact.m_at, its.m_impact_near, its.m_impact_far);
    }
    return result;
}

void CBillboardComponent::begin(const std::vector<StringId>& group_movements, const std::vector<StringId>& strips, const std::vector<StringId>& movements) {
    const CCharClassBillboardComponent* const its = own();
    if (!its) return;
    uint32_t at = one_of(group_movements.size());
    for (BillboardGroup& each : m_groups) {
        if (!group_movements.empty()) {
            each.go_along(picture_pool().movement(its->m_movements, group_movements[at]));
            if (++at >= group_movements.size()) at = 0;
        }
        each.begin(strips, movements, *its);
    }
}

CBillboardComponent* billboards_of(const CEntity& entity) {
    static const StringId kBillboard("BILLBOARD");
    return dynamic_cast<CBillboardComponent*>(entity.part(kBillboard));
}

}  // namespace msr::game
