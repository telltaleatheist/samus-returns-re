#include "game/world/fx_component.h"

#include <string>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/collision/find_contact.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/shared_effects.h"
#include "game/reflection/declare.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"

namespace msr::game {

using crt::canonical;

constexpr const char* kGoesByItself = "action that sets off an effect that goes along by itself";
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

bool joint_of(const CEntity& entity, const char* joint, Matrix& out) {
    HeldModel* const model = model_of(entity);
    return model && joint && model->m_object.m_item->joint_place(StringId(joint), out);
}

void put_at(Matrix& matrix, const Vector3& at) { matrix.rows[0][3] = at.x, matrix.rows[1][3] = at.y, matrix.rows[2][3] = at.z; }
Vector3 place_in(const Matrix& matrix) { return {matrix.rows[0][3], matrix.rows[1][3], matrix.rows[2][3]}; }

}  // namespace

void CFXComponent::set_all_active(MemoryStream&) { isnt_ported("SetAllEffectsActive"); }
void CFXComponent::set_active(MemoryStream&) { isnt_ported("SetEffectActive"); }
void CFXComponent::set_enabled(MemoryStream&) { isnt_ported("SetEffectEnabled"); }

void CFXComponent::set_visible(bool visible) {
    if (m_visible == visible) return;
    m_visible = visible;
    if (!visible) end_dissolving();
}

int32_t CFXComponent::call(FunctionCall& given) {
    static const StringId kInitDissolve("InitDisolveFX");
    static const StringId kOthers[] = {StringId("SetSceneIdx"), StringId("FXCreateAndLink"), StringId("FXLink"), StringId("FXCreateCustomMaterial"), StringId("FXCreatePool"), StringId("FXDisableOnEmpty"),
                                       StringId("FXDisableOnStart"), StringId("FXEnableCulling"), StringId("FXHitType"), StringId("FXInheritFatherVisiblity"), StringId("FXSetNodeCount"), StringId("FXSetScale"),
                                       StringId("InitDamageFX"), StringId("SetSelectedFXEnabled"), StringId("SetSelectedFXRadius")};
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

void CFXComponent::happened(int16_t kind, NamedValues& with) {
    switch (kind) {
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
    if (uint8_t(kind) != 0) return isnt_ported("action that sets off something else than particles");
    if (name.length() > 0) return isnt_ported("action that sets off an effect with a name");
    if (goes_by_itself(where.link) && !on_floor) return isnt_ported(kGoesByItself);
    HeldEffect* const held = shared_effects().take(StringId(path.c_str()));
    if (!held) return;
    EffectInPass& effect = held->m_object;
    effect.m_with_scene = entity->drift_factor != 1.0f;
    effect.m_least_speed = entity->drift_factor;
    effect.set_scale({1, 1, 1});
    held->set_on(false), held->set_on(true);          // from here on: what goes along is where it belongs at once, and gets its size with the next step
    on_floor ? put_on_floor(*held, where) : put(*held, where, whose.c_str());
    effect.set_scale(scale);
    shared_effects().begin(held);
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
        return isnt_ported(kGoesByItself);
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
