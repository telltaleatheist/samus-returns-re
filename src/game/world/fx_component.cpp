#include "game/world/fx_component.h"

#include <algorithm>
#include <string>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/collision/find_contact.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"

namespace msr::game {

using crt::canonical;

constexpr float kTurns = 0x1.45f306p+5f;               // 256 / (2 pi)

constinit CClass CFXComponent::s_class = a_class<CFXComponent, CComponent>("CFXComponent");

void CFXComponent::declare(Declare<CFXComponent>& d) {
    using C = CFXComponent;
    d.field<&C::m_selected_high_radius>("m_fSelectedHighRadius", 250.0f);
    d.field<&C::m_selected_low_radius>("m_fSelectedLowRadius", 350.0f);
    d.told<&C::set_all_active>("SetAllEffectsActive", "bb");
    d.told<&C::set_active>("SetEffectActive", "sbb");
    d.told<&C::set_enabled>("SetEffectEnabled", "sbb");
}

namespace {

void isnt_ported(const char* what) { log_once(std::string("An effects part's ") + what + " isn't ported"); }

HeldModel* model_of(const CEntity& entity) {
    auto* const its = dynamic_cast<CModelUpdaterComponent*>(entity.way(Way::kModelUpdater));
    return its ? its->m_held : nullptr;
}

bool joint_of(const CEntity& entity, const StringId& joint, Matrix& out) {
    HeldModel* const model = model_of(entity);
    return model && model->m_object.m_item->joint_place(joint, out);
}
bool joint_of(const CEntity& entity, const char* joint, Matrix& out) { return joint && joint_of(entity, StringId(joint), out); }

void put_at(Matrix& matrix, const Vector3& at) { matrix.rows[0][3] = at.x, matrix.rows[1][3] = at.y, matrix.rows[2][3] = at.z; }
Vector3 place_in(const Matrix& matrix) { return {matrix.rows[0][3], matrix.rows[1][3], matrix.rows[2][3]}; }

}  // namespace

namespace {

bool read_flag(MemoryStream& from, bool otherwise) {
    uint8_t flag = otherwise;
    from.read(&flag, 1);
    return flag != 0;
}
StringId read_name(MemoryStream& from) {
    char text[MemoryStream::kText + 1];
    from.read_text(text);
    return StringId(text);
}
// Left alone without more to read.
void read_three(MemoryStream& from, Vector3& to) {
    if (!from.has_more()) return;
    for (float* const each : {&to.x, &to.y, &to.z}) from.read(each, sizeof *each);
}

constexpr uint8_t kParticles = 0, kModel = 3;          // what an effect is made of; 4 is a material
bool is_ported(int32_t kind) { return uint8_t(kind) == kParticles || uint8_t(kind) == kModel; }

// FIX (A): without particles the original reads through null.
void let_emit(HeldEffect& effect, bool on) {
    if (ParticleSystem* const its = effect.m_object.particles()) its->set_emits(on);
}

}  // namespace

CFXComponent::~CFXComponent() {
    give_back(true);
    while (!m_followers.empty()) shared_effects().end_following(*m_followers[0]->m_effect);
}

CFXComponent::Follower::Follower(CFXComponent& part, HeldEffect& effect, CEntity& whom, const Where& where)
    : EffectFollower(effect), m_part(&part), m_whom(&whom), m_at(where.at), m_angles(where.angles), m_link(where.link), m_joint(where.joint ? where.joint : "") {
    if (m_link != Link::kWithEntity) effect.set_angles(m_angles);
}

// The last one takes its place.
CFXComponent::Follower::~Follower() {
    std::vector<Follower*>& all = m_part->m_followers;
    std::swap(*std::ranges::find(all, this), all.back());
    all.pop_back();
}

// FIX (A): whom the original goes by after they are gone, and a model that it reads through null.
// Left out: the place that is drawn between two steps (the entity's +0x168).
void CFXComponent::Follower::step(bool in_any_case) const {
    const EffectObject& object = m_effect->m_object;
    CEntity* const whom = m_whom.get();
    const bool by_joint = m_link == Link::kWithJointPlace || m_link == Link::kWithJointTurn;
    if (!whom || (!in_any_case && !(object.m_on && object.m_shown && (by_joint || object.is_alive())))) return;
    Vector3 from{0, 0, 0}, own = m_at;
    if (!by_joint) {
        from = whom->place.place();
    } else if (Matrix joint; joint_of(*whom, m_joint, joint)) {
        from = place_in(joint);
        put_at(joint, {0, 0, 0});
        if (m_link == Link::kWithJointTurn) own = msr::placed(joint, own);
    }
    m_effect->set_place({canonical(from.x + own.x), canonical(from.y + own.y), canonical(from.z + own.z)});
    if (m_link != Link::kWithEntity) return;
    const Vector3 turned = whom->place.angles();
    m_effect->set_angles({canonical(turned.x + m_angles.x), canonical(turned.y + m_angles.y), canonical(turned.z + m_angles.z)});
}

// Left out: the times of what a special ability shows, of being lit up and of the dissolving, and what an action switches (its +0xC8).
void CFXComponent::step(float delta) {
    CComponent::step(delta);
    for (const Follower* const each : m_followers) each->step(false);
}

void CFXComponent::switch_on(HeldEffect& effect, bool on, bool restarts) {
    effect.set_on(on);
    if (restarts) effect.m_object.restart();
    if (!on) return;
    const auto takes_it = [&](const Follower* each) { return each->m_effect == &effect; };
    if (const auto at = std::ranges::find_if(m_followers, takes_it); at != m_followers.end()) (*at)->step(true);
}

CFXComponent::Kept* CFXComponent::kept(const StringId& name) {
    const auto at = std::ranges::find(m_kept, name, &Kept::m_name);
    return at == m_kept.end() ? nullptr : &*at;
}

void CFXComponent::keep(HeldEffect& effect, const StringId& name, const PartCall* told, bool lasts) {
    if (name.empty()) return forget(effect), shared_effects().let_fly(&effect);
    if (const Kept* const before = kept(name)) {
        HeldEffect* const its = before->m_effect;
        forget(*its);
        shared_effects().give_back(its);
    }
    m_kept.push_back({&effect, effect.m_object.m_on, effect.m_object.m_shown, lasts, false, told, name});
}

// The last one takes its place.
void CFXComponent::forget(const HeldEffect& effect) {
    const auto at = std::ranges::find(m_kept, &effect, &Kept::m_effect);
    if (at == m_kept.end()) return;
    std::swap(*at, m_kept.back());
    m_kept.pop_back();
}

void CFXComponent::give_back(bool all) {
    for (size_t i = 0; i < m_kept.size();) {
        if (!all && m_kept[i].m_lasts) {
            ++i;
            continue;
        }
        HeldEffect* const its = m_kept[i].m_effect;
        forget(*its);
        shared_effects().give_back(its);
    }
}

void CFXComponent::enable(const StringId& name, bool on, bool restarts) {
    Kept* const its = kept(name);
    if (!its) return;
    const bool in_play = enabled();
    switch_on(*its->m_effect, on && in_play, false);
    if (!in_play) its->m_was_on = on;
    if (restarts) its->m_effect->m_object.restart();
}

void CFXComponent::activate(const StringId& name, bool on, bool then_off) {
    Kept* const its = kept(name);
    if (!its) return;
    if (on) enable(name, true, false);
    let_emit(*its->m_effect, on);
    if (then_off) its->m_effect->m_object.end_after_last();
}

void CFXComponent::renew() {
    static const StringId kEnabled("Param13"), kActive("Param14");   // of FXCreateAndLink
    CComponent::renew();
    for (Kept& each : m_kept) {
        if (!each.m_lasts) continue;
        bool on = true, active = true;
        if (each.m_told) each.m_told->arguments->get(kEnabled.hash(), &on), each.m_told->arguments->get(kActive.hash(), &active);
        each.m_effect->m_object.restart();
        let_emit(*each.m_effect, active);
        each.m_was_on = on;
        each.m_effect->set_on(on);
    }
}

void CFXComponent::put_away() {
    end_dissolving();
    give_back(false);
}

void CFXComponent::turned_on() {
    for (Kept& each : m_kept) each.m_effect->set_on(each.m_was_on && !each.m_starts_off);
    for (const Follower* const each : m_followers) each->step(false);
}

// Left out: what its action switches when it is broken off.
void CFXComponent::turned_off() {
    for (Kept& each : m_kept) each.m_was_on = each.m_effect->m_object.m_on, each.m_effect->set_on(false);
    end_dissolving();
}

void CFXComponent::set_all_active(MemoryStream& given) {
    const bool on = read_flag(given, false), then_off = read_flag(given, false);
    for (Kept& each : m_kept) {
        let_emit(*each.m_effect, on);
        if (then_off) each.m_effect->m_object.end_after_last();
    }
}

void CFXComponent::set_active(MemoryStream& given) {
    const StringId name = read_name(given);
    const bool on = read_flag(given, false);
    activate(name, on, read_flag(given, false));
}

void CFXComponent::set_enabled(MemoryStream& given) {
    const StringId name = read_name(given);
    const bool on = read_flag(given, false);
    enable(name, on, read_flag(given, false));
}

void CFXComponent::set_visible(bool visible) {
    if (m_visible == visible) return;
    m_visible = visible;
    for (Kept& each : m_kept) {
        if (!visible) each.m_was_shown = each.m_effect->m_object.m_shown;
        each.m_effect->set_shown(visible && each.m_was_shown);
    }
    if (!visible) end_dissolving();
}

int32_t CFXComponent::call(FunctionCall& given) {
    static const StringId kInitDissolve("InitDisolveFX");
    static const StringId kCreate("FXCreateAndLink"), kLink("FXLink"), kStartsOff("FXDisableOnStart"), kCulling("FXEnableCulling"), kScale("FXSetScale");
    static const StringId kOthers[] = {StringId("SetSceneIdx"), StringId("FXCreateCustomMaterial"), StringId("FXCreatePool"), StringId("FXDisableOnEmpty"), StringId("FXHitType"),
                                       StringId("FXInheritFatherVisiblity"), StringId("FXSetNodeCount"), StringId("InitDamageFX"), StringId("SetSelectedFXEnabled"), StringId("SetSelectedFXRadius")};
    if (given.function == kStartsOff) {
        if (Kept* const its = kept(read_name(given.arguments))) its->m_starts_off = true;
        return CComponent::call(given);
    }
    if (given.m30 && given.function == kCreate) return create_and_link(given), 1;
    if (given.m30 && given.function == kLink) return link(given.arguments), 1;
    if (given.m30 && given.function == kCulling) {
        HeldEffect* const its = effect(read_name(given.arguments));
        const bool can = read_flag(given.arguments, false);
        if (its) its->m_object.set_can_be_unseen(can);
        return 1;
    }
    if (given.m30 && given.function == kScale) {
        HeldEffect* const its = effect(read_name(given.arguments));
        Vector3 scale{0, 0, 0};
        read_three(given.arguments, scale);
        if (its) its->m_object.set_scale(scale);
        return 1;
    }
    if (given.function == kInitDissolve && given.m30) {   // its first two texts are the materials' files
        char text[MemoryStream::kText + 1];
        for (int i = 0; i < 2 && given.arguments.has_more(); ++i) given.arguments.read_text(text);
        if (given.arguments.has_more()) {
            given.arguments.read_text(text);
            m_burst = StringId(text);
            if (!*text) m_bursts = false;
        }
        m_dissolves = Dissolves::kNot;
        return 1;
    }
    for (const StringId& each : kOthers)
        if (given.function == each) return isnt_ported(each.c_str()), 1;
    return CComponent::call(given);
}

// "ssssii", then what may be missing: "fff" for the place, "fff" for the angles, "b", "b", and "fff" for the size.
void CFXComponent::create_and_link(FunctionCall& given) {
    MemoryStream& from = given.arguments;
    const StringId name = read_name(from), path = read_name(from);
    char whose[MemoryStream::kText + 1], joint[MemoryStream::kText + 1];
    from.read_text(whose), from.read_text(joint);
    int32_t kind = 0, link = 0;
    from.read(&kind, sizeof kind), from.read(&link, sizeof link);
    Where where;
    where.link = Link(uint8_t(link)), where.joint = joint;
    Vector3 scale{1, 1, 1};
    read_three(from, where.at), read_three(from, where.angles);
    const bool on = !from.has_more() || read_flag(from, true), active = !from.has_more() || read_flag(from, true);
    read_three(from, scale);
    if (!is_ported(kind)) return isnt_ported("effect that is a material");
    const bool lasts = given.from && given.from->lasts;
    HeldEffect* const held = make(path, !lasts, kind);
    if (!held) return;
    put(*held, where, whose);
    keep(*held, name, given.from, lasts);
    activate(name, active, false);
    enable(name, on, false);
    held->m_object.set_scale(scale);
}

// "sssii", and "fff" and "fff" as above. The first number is of no use.
void CFXComponent::link(MemoryStream& given) {
    HeldEffect* const its = effect(read_name(given));
    char whose[MemoryStream::kText + 1], joint[MemoryStream::kText + 1];
    given.read_text(whose), given.read_text(joint);
    int32_t unused = 0, link = 0;
    given.read(&unused, sizeof unused), given.read(&link, sizeof link);
    Where where;
    where.link = Link(uint8_t(link)), where.joint = joint;
    read_three(given, where.at), read_three(given, where.angles);
    if (its) put(*its, where, whose);
}

// FIX (A): one that isn't named is none, where the original looks for what its stack holds.
void CFXComponent::happened(int16_t kind, NamedValues& with) {
    static const StringId kName("Name"), kEnable("Enable"), kReset("Reset"), kActive("Active"), kThenOff("DisableOnEmpty"), kTime("Time"), kTo("IntensityDst"), kFrom("IntensitySrc"),
        kEnableBefore("EnableBefore"), kDisableAfter("DisableAfter");
    String name;
    HeldEffect* its = nullptr;
    const auto flag = [&with](const StringId& which, bool otherwise) { return with.get(which.hash(), &otherwise), otherwise; };
    const auto number = [&with](const StringId& which, float otherwise) { return with.get_number(which, &otherwise), otherwise; };
    if ((kind == 115 || kind == 116 || kind == 128 || kind == 130 || kind == 132) && (!with.get(kName.hash(), &name) || !(its = effect(StringId(name.c_str()))))) return;
    switch (kind) {
        case 115: its->m_object.fade_to(number(kTo, 0.0f), number(kTime, 0.0f), number(kFrom, -1.0f), flag(kEnableBefore, false), flag(kDisableAfter, false)); return;
        case 116: forget(*its), shared_effects().give_back(its); return;
        case 128: return switch_on(*its, flag(kEnable, true), flag(kReset, false));
        case 130:
            let_emit(*its, flag(kActive, true));
            if (flag(kThenOff, false)) its->m_object.end_after_last();
            return;
        case 132: forget(*its), shared_effects().let_fly(its); return;
        case 86: burst(); return;
        case 114: show_once(with); return;
        default: log_once("What an action sets off with number " + std::to_string(kind) + " isn't ported");
    }
}

// Once until it is put away or turned off: as long as it dissolves. Left out: the dissolving itself.
void CFXComponent::burst() {
    static const StringId kDeath("system/fx/generic/enemydeath.bcptl");
    if (!m_visible || m_dissolves != Dissolves::kNot) return;
    const HeldModel* const model = model_of(*entity);
    if (!model || !model->m_object.m_shown || entity->is_going) return;
    m_dissolves = Dissolves::kNow;
    if (m_bursts) shared_effects().fire(m_burst.empty() ? kDeath : m_burst, entity->place.place(), {0, 0, 0}, entity->drift_factor, {1, 1, 1});
}

// FIX (A): what isn't said is 0, where the original takes the kind, the link and whether it is on the floor from what its stack holds.
void CFXComponent::show_once(NamedValues& with) {
    static const StringId kName("Name"), kKind("Type"), kPath("Path"), kLink("LinkType"), kWhose("Target"), kJoint("Additional"), kOnFloor("DropToFloor");
    static const StringId kAt[] = {StringId("Position Offset X"), StringId("Position Offset Y"), StringId("Position Offset Z")};
    static const StringId kTurned[] = {StringId("Angle Offset X"), StringId("Angle Offset Y"), StringId("Angle Offset Z")};
    static const StringId kScale[] = {StringId("Scale X"), StringId("Scale Y"), StringId("Scale Z")};
    String name, path, whose, joint;
    int32_t kind = 0, link = 0;
    bool on_floor = false;
    Where where;
    Vector3 scale{1, 1, 1};
    with.get(kName.hash(), &name);
    with.get(kKind.hash(), &kind);
    with.get(kPath.hash(), &path);
    with.get(kLink.hash(), &link);
    with.get(kWhose.hash(), &whose);
    const bool names_joint = with.get(kJoint.hash(), &joint);
    with.get(kOnFloor.hash(), &on_floor);
    const auto take = [&with](const StringId (&names)[3], Vector3& to) { with.get_number(names[0], &to.x), with.get_number(names[1], &to.y), with.get_number(names[2], &to.z); };
    take(kAt, where.at), take(kTurned, where.angles), take(kScale, scale);
    where.link = Link(uint8_t(link)), where.joint = names_joint ? joint.c_str() : nullptr;
    if (!is_ported(kind)) return isnt_ported("action that sets off a material");
    HeldEffect* const held = make(StringId(path.c_str()), true, kind);
    if (!held) return;
    on_floor ? put_on_floor(*held, where) : put(*held, where, whose.c_str());
    held->m_object.set_scale(scale);
    keep(*held, StringId(name.c_str()), nullptr, false);
    switch_on(*held, true, false);
    let_emit(*held, true);
}

// Null: there is no such file.
HeldEffect* CFXComponent::make(const StringId& path, bool made_ahead, int32_t kind) {
    HeldEffect* const held = shared_effects().take(path, made_ahead, uint8_t(kind) == kModel);
    if (!held) return nullptr;
    EffectObject& effect = held->m_object;
    effect.m_with_scene = entity->drift_factor != 1.0f;
    effect.m_least_speed = entity->drift_factor;
    effect.set_scale({1, 1, 1});
    held->set_on(false), held->set_on(true);          // from here on: what goes along is where it belongs at once, and gets its size with the next step
    return held;
}

void CFXComponent::put(HeldEffect& effect, const Where& where, const char* whose) {
    CEntity* its = entity;
    if (*whose) its = StringId(whose) == StringId("_player_") ? game_entities().m_player.get() : game_entities().find(StringId(whose), EntityLists::kAsScripts);
    if (where.link == Link::kNone) {
        effect.set_place(where.at);
        effect.set_angles(where.angles);
        return;
    }
    Matrix from;
    if (!its) return;
    if (where.link == Link::kEntity) {
        from = its->place.matrix();
    } else if (where.link == Link::kModel) {
        HeldModel* const model = model_of(*its);
        if (!model) return;
        from = turn_by(model->m_object.m_place.angles());
        put_at(from, model->m_object.m_place.place());
    } else if (where.link == Link::kWithModel || where.link == Link::kWithJoint) {
        HeldModel* const model = model_of(*its);
        if (!model || (where.link == Link::kWithJoint && !where.joint)) return;
        const Vector3 &at = where.at, &angles = where.angles;
        Matrix own = turn_matrix({canonical(angles.x * kTurns), canonical(angles.y * kTurns), canonical(angles.z * kTurns)});   // @ 0x00521AF8
        put_at(own, {canonical(0.0f + at.x), canonical(0.0f + at.y), canonical(0.0f + at.z)});
        where.link == Link::kWithModel ? effect.hang_on(*model, own) : effect.hang_on(*model, StringId(where.joint), own);
        return;
    } else if (goes_by_itself(where.link)) {
        auto made = std::make_unique<Follower>(*this, effect, *its, where);
        m_followers.push_back(made.get());
        shared_effects().m_followers.insert(shared_effects().m_followers.begin(), std::move(made));
        return;
    } else if (where.link != Link::kJoint || !joint_of(*its, where.joint, from)) {
        return;
    }
    Matrix own = turn_by(where.angles);
    put_at(own, where.at);
    from = product(from, own);
    effect.set_place(place_in(from));
    effect.set_angles(angles_of(from));
}

// On what is below the entity, its model or its joint, wherever the effect itself is put beside it. The floor is looked for from a little above, as it may stand in it.
void CFXComponent::put_on_floor(HeldEffect& effect, Where where) {
    constexpr float kAbove = 5.0f, kDown = 500.0f;
    constexpr uint32_t kFloors = 9;
    Vector3 under{0, 0, 0};
    switch (where.link) {
        case Link::kNone: under = where.at; break;
        case Link::kEntity: case Link::kWithEntity: case Link::kWithPlace:
            under = entity->place.place(), where.link = Link::kEntity;
            break;
        case Link::kModel: case Link::kWithModel:
            if (const HeldModel* const model = model_of(*entity)) under = model->m_object.m_place.place(), where.link = Link::kModel;
            break;
        default:
            if (Matrix joint; where.link <= Link::kWithJointTurn && joint_of(*entity, where.joint, joint)) under = place_in(joint), where.link = Link::kJoint;
    }
    put(effect, where, "");
    if (!g_level_shapes) return;
    const Vector2 from{under.x, canonical(under.y + kAbove)}, to{under.x, canonical(from.y - kDown)};
    NearestTouch floor(under);
    if (!g_level_shapes->m_space.test_line(kFloors, {from, to, {canonical(to.x - from.x), canonical(to.y - from.y)}}, &floor)) return;
    Vector3 place = effect.m_object.m_place.place();
    place.y = floor.m_touch.m_contact.m_at.y;
    effect.set_place(place);
}

}  // namespace msr::game
