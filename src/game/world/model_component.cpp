#include "game/world/model_component.h"

#include <bit>
#include <cstring>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/shader_list.h"
#include "game/reflection/declare.h"
#include "game/resource/resource_manager.h"
#include "game/world/actor_class_parts.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/interpolation_component.h"
#include "game/world/texture_folders.h"

namespace msr::game {

using crt::canonical;

constinit CClass CModelUpdaterComponent::s_class = a_class<CModelUpdaterComponent, CComponent>("CModelUpdaterComponent");

// @ 0x003A84B4
void CModelUpdaterComponent::declare(Declare<CModelUpdaterComponent>& d) {
    using C = CModelUpdaterComponent;
    d.function<&C::set_mesh_visible>("SetMeshVisible");
    d.told<&C::link_to>("LinkTo", "ssbfffbfff");
    d.function<&C::unlink>("Unlink");
    d.function<&C::set_place_offset>("SetPosWorldOffset");
    d.function<&C::set_angle_offset>("SetAngWorldOffset");
    d.function<&C::load_by_fusion>("LoadModelByFusion");
}

namespace {

constexpr float kShakesEach = 0.1f;   // seconds, at 0x003AB23C

using Text = char[MemoryStream::kText + 1];

// A number from -most to most.
float to_a_side(float most) {
    const float part = canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
    return canonical(-most + canonical(part * canonical(most + most)));
}

}  // namespace

void CModelUpdaterComponent::let_go() {
    if (g_frame_drawing)
        delete_held(m_held, pass());
    else
        delete m_held;   // FIX (A): the scene went first, which the original's never does
    m_held = nullptr;
}

// FIX (A): nothing without a scene, where the original reads through null.
bool CModelUpdaterComponent::load(const char* file, const char* second) {
    if (!g_frame_drawing || !g_shader_list) return false;
    if (entity->mE4 != 0 && m_held) return false;
    HeldModel* made;
    {
        const TextureFolders folders(g_shader_list->resources(), file, second);
        made = make_held_model(StringId(file), StringId(second));
    }
    let_go();   // after it, so that a file that both have isn't read again: the original's goes at the next frame
    m_held = made;
    if (!m_held) return false;
    stand();
    return true;
}

void CModelUpdaterComponent::stand() {
    put_in_pass(m_held->m_marks, m_held->m_object, enabled() ? pass() : -1);
    const float scale = entity->place.scale().x;
    m_held->set_scale({scale, scale, scale});
    m_held->set_on(enabled());
    m_held->set_shown(m_visible);
    find_floor();
}

void CModelUpdaterComponent::find_floor() {
    static const StringId kFloor("DC_Floor");
    Matrix at;
    if (m_held->m_object.m_item->joint_at_rest(kFloor, at)) m_floor = -at.rows[1][3];
}

void CModelUpdaterComponent::load_by_fusion(const char* file, const char* fusion_file) { load(g_game && g_game->m_fusion ? fusion_file : file, ""); }

void CModelUpdaterComponent::pre_begin_play() {
    if (!settings || !is_a(*settings, &CCharClassModelUpdaterComponent::s_class)) return;   // FIX (A): the original takes any for its own
    const auto& its = static_cast<const CCharClassModelUpdaterComponent&>(*settings);
    m_place_offset = its.place_offset;
    m_angle_offset = its.angle_offset;
}

// Left out: what its entity's grapple part has to say, and what no file or script of the cartridge asks for. docs/entities.md, "The model".
void CModelUpdaterComponent::step(float delta) {
    CComponent::step(delta);
    if (!m_held) return;                             // FIX (A), of the next: the original reads through null without a model
    step_action_colors();
    const bool hangs = m_hangs_on.get();
    Vector3 at = hangs ? Vector3{0, 0, 0} : shown_place(*entity), angles = hangs ? Vector3{0, 0, 0} : shown_angles(*entity);
    if (!hangs && m_turned_around) angles.y = canonical(entity->place.angles().y - 0x1.921fb6p1f);
    if (m_shakes_for > 0) {
        m_since_shake = canonical(m_since_shake + delta);
        if (std::bit_cast<int32_t>(m_since_shake) > std::bit_cast<int32_t>(kShakesEach)) {
            m_shakes_for = canonical(m_shakes_for - kShakesEach);
            m_since_shake = 0;
            if (m_shakes_for <= 0) m_shakes_for = -1.0f;
            at.x = canonical(at.x + to_a_side(m_shakes_by));
            at.y = canonical(at.y + to_a_side(m_shakes_by));
            at.z = canonical(at.z + 0.0f);
        }
    }
    const auto moved = [](const Vector3& a, const Vector3& b) { return Vector3{canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; };
    m_held->m_attachment.set_carries(false);
    m_held->set_place(moved(at, m_place_offset));
    m_held->set_angles(moved(angles, m_angle_offset));
    const CAnimationComponent* const its = animation_of(*entity);
    const CGrabComponent* const holds = grab_of(*entity);
    if (m_steps_at_once || m_held->m_attachment.m_first || (holds && holds->is_in_grab()) || g_drawer->m_in_cutscene || (its && its->steps_joints_at_once())) m_held->step_at_once(delta, its && its->steps_hidden());
    m_held->m_attachment.set_carries(true);
    m_in_view = !m_held->m_object.m_unseen;
    if (m_in_view) m_seen_at = g_clock->seconds_since_start();
}

// Its materials change to the action's colors as the tag comes, and back as it is gone. One that follows without a break isn't read. A number that isn't said is the one before it, as said, and a name
// or the seconds what the last such action said.
void CModelUpdaterComponent::step_action_colors() {
    static const StringId kTag("Material Property Transition"), kIn("In"), kOut("Out"), kNames[] = {StringId("Name1"), StringId("Name2"), StringId("Name3")},
        kColors[3][4] = {{StringId("ColorR1"), StringId("ColorG1"), StringId("ColorB1"), StringId("Alpha1")},
                         {StringId("ColorR2"), StringId("ColorG2"), StringId("ColorB2"), StringId("Alpha2")},
                         {StringId("ColorR3"), StringId("ColorG3"), StringId("ColorB3"), StringId("Alpha3")}};
    const CAnimationComponent* const plays = animation_of(*entity);
    NamedValues* const says = plays ? plays->tag(kTag) : nullptr;
    if (!says && !m_action_colors) return;
    if (!m_action_colors) m_action_colors = std::make_unique<ActionColors>();
    ActionColors& its = *m_action_colors;
    DrawnModel& model = *m_held->m_object.m_item;
    if (says && !its.m_on) {
        says->get(kIn.hash(), &its.m_in);
        says->get(kOut.hash(), &its.m_out);
        float said = 0;
        for (size_t i = 0; i < 3; ++i) {
            if (String name; says->get(kNames[i].hash(), &name)) its.m_materials[i] = StringId(name.c_str());
            if (its.m_materials[i].empty()) continue;
            for (size_t part = 0; part < 4; ++part) {
                says->get(kColors[i][part].hash(), &said);
                its.m_to[i][part] = said <= 0 ? 0.0f : std::bit_cast<int32_t>(said) >= std::bit_cast<int32_t>(1.0f) ? 1.0f : said;
            }
        }
        for (size_t i = 0; i < 3; ++i) model.mix_color(its.m_materials[i], 0, its.m_before[i]);
        for (size_t i = 0; i < 3; ++i) model.change_mix_color(its.m_materials[i], 0, its.m_to[i], its.m_in);
        its.m_on = true;
    } else if (!says && its.m_on) {
        for (size_t i = 0; i < 3; ++i) model.change_mix_color(its.m_materials[i], 0, its.m_before[i], its.m_out);
        its.m_on = false;
    }
}

void CModelUpdaterComponent::turned_on() {
    if (!m_held) return;
    put_in_pass(m_held->m_marks, m_held->m_object, pass());
    m_held->set_on(true);
    m_held->step_at_once(0.0f, false);
}

void CModelUpdaterComponent::turned_off() {
    if (!m_held) return;
    take_from_pass(m_held->m_marks, m_held->m_object);
    m_held->set_on(false);
}

void CModelUpdaterComponent::put_away() {
    if (!m_held) return;
    DrawnModel& model = *m_held->m_object.m_item;
    model.model()->m_skeleton->m_settled = false;
    model.take_file_colors();
}

void CModelUpdaterComponent::set_visible(bool visible) {
    if (m_visible == visible) return;
    m_visible = visible;
    if (m_held) m_held->set_shown(visible);
}

// FIX (A): a number of a color, or the seconds, that isn't said is 0, and "Visible" a yes, where the original takes what its stack holds.
void CModelUpdaterComponent::happened(int16_t kind, NamedValues& with) {
    static const StringId kPart("Node"), kEnabled("Enabled"), kMaterial("MaterialName"), kWhich("PropertyName"), kSeconds("Time"),
        kColor[] = {StringId("ColorR"), StringId("ColorG"), StringId("ColorB"), StringId("ColorA")};
    if (kind == 85) {
        static const StringId kVisible("Visible");
        bool visible = true;
        with.get(kVisible.hash(), &visible);
        set_visible(visible);
        return;
    }
    if (!m_held) return;
    if (kind == 77 || kind == 78) {
        String part;
        with.get(kPart.hash(), &part);
        show_part(StringId(part.c_str()), kind == 78);
    } else if (kind == 224) {
        bool can = true;
        with.get(kEnabled.hash(), &can);
        m_held->m_object.set_can_be_unseen(can);
    } else if (kind == 162 || kind == 163) {
        String material;
        int32_t which = 0;
        float color[4]{}, seconds = 0;
        with.get(kMaterial.hash(), &material);
        with.get(kWhich.hash(), &which);
        for (int i = 0; i < 4; ++i) with.get_number(kColor[i], &color[i]);
        DrawnModel& model = *m_held->m_object.m_item;
        if (kind == 162) {
            model.set_mix_color(StringId(material.c_str()), uint32_t(which), color);
            return;
        }
        with.get_number(kSeconds, &seconds);
        for (float& each : color)
            if (each < 0.0f) each = 1.0f;
        model.change_mix_color(StringId(material.c_str()), uint32_t(which), color, seconds);
    }
}

void CModelUpdaterComponent::placed(const Vector3& at) {
    if (m_held) m_held->set_place(at);
}

void CModelUpdaterComponent::turned(const Vector3& angles) {
    if (m_held) m_held->set_angles(angles);
}

bool CModelUpdaterComponent::is_out_of_view() const { return m_held && m_held->m_object.m_unseen; }

// What it is registered with has a yes or no before the angles (0x003A86E8), and here they are read as if it weren't there (0x003AAD6C): so what a script says of them is lost.
void CModelUpdaterComponent::link_to(MemoryStream& given) {
    Text other, joint;
    uint8_t stays = 0;
    Vector3 place{0, 0, 0}, angles{0, 0, 0};
    given.read_text(other);
    given.read_text(joint);
    given.read(&stays, 1);
    for (float* const each : {&place.x, &place.y, &place.z, &angles.x, &angles.y, &angles.z}) given.read(each, sizeof *each);
    const CEntity* const whose = m_held ? game_entities().find(StringId(other), EntityLists::kAsScripts) : nullptr;
    auto* const its = whose ? dynamic_cast<CModelUpdaterComponent*>(whose->way(Way::kModelUpdater)) : nullptr;
    if (!its || !its->m_held) return;
    if (stays) log_once("A model that is hung on another where it is hangs elsewhere, as that isn't ported");
    unlink();
    Matrix at;
    const StringId name(joint);
    if (!its->m_held->m_object.m_item->joint_place(name, at)) return;
    m_hangs_on = ObjectRef(its);
    m_held->m_attachment.hang_on(its->m_held->m_attachment, its->m_held->m_object.m_item->joint_number(name), place_turn_and_scale(place, angles, {1, 1, 1}));
}

void CModelUpdaterComponent::unlink() {
    if (!m_hangs_on.get()) return;
    m_held->m_attachment.let_go();
    m_hangs_on.clear();
}

void animate_materials_again(const CEntity& entity) {
    CComponent* const its = entity.way(Way::kModelUpdater);
    DrawnModel* const drawn = its ? its->drawn_model() : nullptr;
    if (drawn && drawn->model()) drawn->model()->animate_materials_again();
}

DrawnModel* CModelUpdaterComponent::drawn_model() { return m_held ? m_held->m_object.m_item : nullptr; }

void CModelUpdaterComponent::show_part(const StringId& name, bool shown) {
    if (m_held) m_held->show_part(name, shown);
}

void CModelUpdaterComponent::set_mesh_visible(const char* mesh, bool visible) { show_part(StringId(mesh), visible); }

void CModelUpdaterComponent::set_place_offset(float x, float y, float z) {
    m_place_offset = {x, y, z};
    step(0);
}

void CModelUpdaterComponent::set_angle_offset(float x, float y, float z) {
    m_angle_offset = {x, y, z};
    step(0);
}

// The levels tell 658 models a number (SetScenarioParams): the original reads it and forgets it (0x003A8878), so ours doesn't read it.
int32_t CModelUpdaterComponent::call(FunctionCall& given) {
    static const StringId kSetPass("SetSceneIdx"), kSetRoot("SetModelRootNodeName"), kLoad("LoadModel"), kShowRandom("ShowRandomNode"), kSetVisible("SetVisible"),
        kSetShadows("SetShadowsFlags"), kSetSphere("SetCullingSphere"), kSetAtOnce("SetSynchronousUpdate");
    const StringId& name = given.function;
    MemoryStream& values = given.arguments;
    if (name == kSetPass) {
        m_pass = -1;
        values.read(&m_pass, sizeof m_pass);
    } else if (name == kSetRoot) {
        Text root;
        values.read_text(root);
        m_root = StringId(root);
    } else if (name == kLoad) {
        return load(given);
    } else if (name == kShowRandom) {
        show_random_part(values);
    } else if (name == kSetVisible) {
        uint8_t visible = 0;
        values.move_to(0);
        values.read(&visible, 1);
        set_visible(visible != 0);
    } else if (name == kSetShadows) {
        return m_held != nullptr;                    // it reads two numbers and does nothing with them
    } else if (name == kSetSphere && given.m30) {
        float radius = -1.0f;
        Vector3 center{0, 0, 0};
        values.move_to(0);
        for (float* const each : {&radius, &center.x, &center.y, &center.z}) values.read(each, sizeof *each);
        if (radius >= 0 && m_held) {                 // FIX (A): the original writes through null without a model
            Bounds sphere;
            sphere.set_center(center);
            sphere.set_radius(radius);
            m_held->m_object.set_sphere(sphere);
        }
    } else if (name == kSetAtOnce && given.m30) {
        uint8_t at_once = m_steps_at_once;
        values.move_to(0);
        values.read(&at_once, 1);
        m_steps_at_once = at_once != 0;
    } else {
        return CComponent::call(given);
    }
    return 1;
}

// One name or two. FIX (A): the original has room for 127 letters each.
bool CModelUpdaterComponent::load(FunctionCall& given) {
    Text file, second = "";
    given.arguments.read_text(file);
    if (given.arguments.has_more()) given.arguments.read_text(second);
    return load(file, second);
}

// Of the parts name1, name2 and so on one is shown, and the others not. FIX (A): the original has room for a name of 63 letters.
void CModelUpdaterComponent::show_random_part(MemoryStream& given) {
    Text start;
    int32_t first = 0, last = 0;
    given.read_text(start);
    given.read(&first, sizeof first);
    given.read(&last, sizeof last);
    const int64_t count = int64_t(last) - first + 1;
    const int32_t chance = crt::random();
    if (count <= 0) return;
    const int64_t chosen = first + chance % count;
    for (int64_t i = first; i <= last; ++i) show_part(StringId((start + std::to_string(i)).c_str()), i == chosen);
}

Vector3 foot_of(const CEntity& entity) {
    const Vector3 at = entity.place.place();
    const auto* const model = dynamic_cast<const CModelUpdaterComponent*>(entity.way(Way::kModelUpdater));
    return {at.x, crt::canonical(at.y - (model ? model->m_floor : 0.0f)), at.z};
}

}  // namespace msr::game
