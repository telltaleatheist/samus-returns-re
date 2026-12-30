#include "game/graphics/model_in_pass.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

#include "crt/arm_float.h"
#include "game/graphics/drawer.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/model_motion.h"
#include "game/graphics/model_object.h"
#include "game/math/interpolate.h"
#include "game/math/unit.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/model.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

using crt::canonical;

namespace {

uint32_t made = 0;

float largest(const Vector3& v) {
    const float x = v.y > v.x ? v.y : v.x;
    return v.z > x ? v.z : x;
}

}  // namespace

DrawnModel::DrawnModel() : DrawnItem{kModelItem, 1, reinterpret_cast<ItemHolder*>(this)}, m_made_as(made++) {}

DrawnModel::~DrawnModel() {
    stop();
    delete m_motion;
}

void DrawnModel::set_in_pool(bool in) {
    if (m_in_pool && !in) g_large_items->give_back_all(*this);
    m_in_pool = in;
}

void DrawnModel::stop() {
    set_in_pool(false);
    show(nullptr);
    if (!m_motion || !m_motion->m_animation) return;
    if (m_motion->m_own) m_motion->m_own->m_main->m_animation = nullptr;   // the original's player keeps the address
    m_motion->m_animation->set(nullptr);
}

void DrawnModel::show(resource::Resource* file) {
    m_corner_lights = true;
    m_shown = false;
    if (ModelObject* const old = model()) {
        resource::Resource* const from = old->m_resource;
        m_drawn = nullptr;
        // FIX (A): a tree that moved it, and whose player stays, knows that it is gone. The original's keeps the address.
        if (m_motion && m_motion->m_player && m_motion->m_player->m_model == old) m_motion->m_player->m_model = nullptr;
        delete old;
        if (from) from->manager().give_back(from);
    }
    if (!file) return;
    m_file = file;
    file->add_use();
    auto made = std::make_unique<ModelObject>();
    made->set_resource(file);
    if (!made->m_skeleton) {   // it isn't a model's file. FIX (A): the original goes on with null
        file->manager().give_back(file);
        return;
    }
    PointBox box;
    for (const ObjectNode& node : made->m_nodes) {
        if (!node.m_mesh) continue;   // FIX (A): the original reads through null
        for (const Vector3& corner : node.m_mesh->m_corners) box.take(corner);
    }
    m_bounds.set_center(box.middle());
    const float wide = box.x.size(), high = box.y.size(), deep = box.z.size();
    m_bounds.set_radius(canonical(std::sqrt(wide * wide + high * high + deep * deep) * 0.5f));
    float(&rows)[4][4] = m_place.m_matrix.rows;
    rows[0][3] = m_bounds.m_center.x;
    rows[1][3] = m_bounds.m_center.y;
    rows[2][3] = m_bounds.m_center.z;
    made->step(0.0f);
    if (!m_motion) m_motion = new ModelMotion;
    ModelMotion& motion = *m_motion;
    motion.m_pose.begin(*made->m_skeleton);
    hang_in(*made, motion.m_pose);
    if (motion.m_player) motion.m_player->m_model = made.get();
    if (resource::GraphicsResource* const from = made->m_graphics->model()->animation()) {
        auto animation = std::make_unique<LoadedAnimation>();
        animation->set(from);
        if (!motion.m_player) {
            motion.m_own = std::make_unique<AnimationPlayer>(*made);
            motion.m_player = motion.m_own.get();
            m_holds_still = false;
        }
        // FIX (A): for a second model with an animation, and under a tree, the original goes on with null.
        if (PlayedAnimation* const main = motion.m_player->m_main) {
            main->m_runs = true;
            main->play(-1.0f, animation->m_object.get());
            motion.m_player->m_starts_over = true;
        }
        motion.m_animation = std::move(animation);
    }
    for (const auto& animation : made->m_material_animations)
        if (animation) animation->m_runs = animation->m_name.empty();   // 0x001D58C0 looks the others up in a table that ours doesn't have
    m_drawn = made.release();
    m_shown = true;
}

// The original also goes on here for what isn't shown when a flag of the drawer's (+0xCEB9) is on. What sets it: not looked for.
void DrawnModel::step(float seconds, bool hidden_too) {
    if (!model()) return;   // FIX (A): the original reads through null
    if (!m_shown && !hidden_too && !(m_in_pool && moves())) return step_changes(seconds);
    if (m_with_scene) seconds = canonical(g_drawer->m_speed * seconds);
    if (m_motion && m_motion->m_player && m_motion->m_player->move(m_motion->m_pose, seconds, m_holds_still)) m_settled = false;
    if (m_settled) return;
    step_changes(seconds);
    model()->step(seconds);
    m_settled = m_with_scene = true;
}

void DrawnModel::step_at_once(float seconds, bool hidden_too) {
    m_settled = m_with_scene = false;
    step(seconds, hidden_too);
}

bool DrawnModel::moves() const { return (m_motion && m_motion->m_player) || (model() && !model()->m_material_animations.empty()); }

bool DrawnModel::set_mix_color(const StringId& material, uint32_t which, const float (&color)[4]) {
    const int32_t found = model() ? model()->find_material(material) : -1;
    if (found >= 0) set_mix_color(uint32_t(found), which, color);
    return found >= 0;
}

void DrawnModel::set_mix_color(uint32_t material, uint32_t which, const float (&color)[4]) {
    float held[4];
    std::transform(color, color + 4, held, unit);
    model()->set_mix_color(material, which, held);
    for (uint32_t i = 0; i < m_change_count; ++i)   // what takes the place of one that is over isn't looked at, as in the original
        if (m_changes[i].m_material == material && m_changes[i].m_which == which) std::swap(m_changes[i], m_changes[--m_change_count]);
}

bool DrawnModel::mix_color(const StringId& material, uint32_t which, float (&out)[4]) const {
    const int32_t found = model() ? model()->find_material(material) : -1;
    if (found < 0 || which >= 3) return false;
    const float* const now = model()->m_materials[size_t(found)].m_mix[which];
    std::transform(now, now + 4, out, unit);
    return true;
}

// FIX (A): nothing for a fourth color, which the original would begin with the object's own first words.
bool DrawnModel::change_mix_color(const StringId& material, uint32_t which, const float (&color)[4], float seconds) {
    const int32_t found = model() ? model()->find_material(material) : -1;
    return found >= 0 && change_mix_color(uint32_t(found), which, color, seconds);
}

bool DrawnModel::change_mix_color(uint32_t material, uint32_t which, const float (&color)[4], float seconds) {
    if (which >= 3) return false;
    MixChange* const end = m_changes + m_change_count;
    MixChange* const change = std::find_if(m_changes, end, [&](const MixChange& one) { return one.m_material == material && one.m_which == which; });
    if (change == end) {
        if (m_change_count == std::size(m_changes)) return false;
        ++m_change_count;
    }
    const float* const now = model()->m_materials[material].m_mix[which];
    std::transform(now, now + 4, change->m_from, unit);
    std::transform(color, color + 4, change->m_to, unit);
    change->m_left = change->m_seconds = seconds;
    change->m_material = material;
    change->m_which = which;
    return true;
}

void DrawnModel::take_file_colors() {
    m_change_count = 0;
    for (Material& material : model()->m_materials) material.take_file_colors();
}

void DrawnModel::set_corner_lights(bool on) {
    if (m_corner_lights == on) return;
    m_corner_lights = on;
    if (model())   // FIX (A): the original reads through null
        for (Material& material : model()->m_materials) material.m_corner_lights = on;
}

// One that is to take no time ends with the color it began with: 0 / 0 counts as 1.
void DrawnModel::step_changes(float seconds) {
    if (!(seconds > 0.0f)) return;
    for (uint32_t i = 0; i < m_change_count;) {
        m_changes[i].m_left = canonical(m_changes[i].m_left - seconds);
        MixChange change = m_changes[i];
        if (change.m_left < 0.0f) {
            change.m_left = m_changes[i].m_left = 0;
            std::swap(m_changes[i], m_changes[--m_change_count]);
        } else {
            ++i;
        }
        const float part = canonical(change.m_left / change.m_seconds);
        float now[4];
        for (int k = 0; k < 4; ++k) now[k] = unit(interpolate(change.m_to[k], change.m_from[k], part));
        model()->set_mix_color(change.m_material, change.m_which, now);
    }
}

void DrawnModel::move_by(AnimationPlayer& player) {
    if (!m_motion) m_motion = new ModelMotion;
    if (m_motion->m_player) m_motion->m_player->m_motion = nullptr;
    if (player.m_motion) player.m_motion->m_player = nullptr;
    m_motion->m_player = &player;
    player.m_motion = m_motion;
    m_holds_still = true;
    player.m_model = model();
}

bool DrawnModel::joint_place(const StringId& name, Matrix& out) {
    if (!model()) return false;   // FIX (A): the original reads through null
    model()->settle();
    const Joint* const joint = model()->m_skeleton->find(name.hash());
    if (joint) out = product(m_place.matrix(), joint->m_in_model);
    return joint != nullptr;
}

bool DrawnModel::joint_place(int32_t number, Matrix& out) {
    if (!model() || number < 0 || size_t(number) >= model()->m_skeleton->m_joints.size()) return false;   // FIX (A): the original reads on through null and past the joints
    model()->settle();
    out = product(m_place.matrix(), model()->m_skeleton->m_joints[size_t(number)].m_in_model);
    return true;
}

bool DrawnModel::place_joint(const StringId& name, const Matrix& at) {
    const Joint* const joint = model() ? model()->m_skeleton->find(name.hash()) : nullptr;   // FIX (A): the original reads through null without a model, or a parent
    if (!joint || !joint->m_parent) return false;
    const Matrix in_parent = product(inverse(product(m_place.matrix(), joint->m_parent->m_in_model)), at);
    if (Matrix* const its = m_motion ? m_motion->m_pose.find(name.hash()) : nullptr) *its = in_parent;
    return true;
}

int32_t DrawnModel::joint_number(const StringId& name) {
    const Joint* const joint = model() ? model()->m_skeleton->find(name.hash()) : nullptr;   // FIX (A): the original reads through null without a model
    return joint ? int32_t(joint - model()->m_skeleton->m_joints.data()) : -1;
}

bool DrawnModel::joint_at_rest(const StringId& name, Matrix& out) {
    const Joint* joint = model() ? model()->m_skeleton->find(name.hash()) : nullptr;   // FIX (A): the original reads through null without a model
    if (!joint) return false;
    out = scale_matrix(1, 1, 1);
    for (; joint; joint = joint->m_parent) out = product(*joint->m_at_rest, out);
    const Vector3& scale = m_place.scale();
    out = product(scale_matrix(scale.x, scale.y, scale.z), out);
    return true;
}

bool DrawnModel::joint_at_rest_in_parent(const StringId& name, Matrix& out) const {
    const Joint* const joint = model() ? model()->m_skeleton->find(name.hash()) : nullptr;   // FIX (A): the original reads through null without a model
    if (joint) out = *joint->m_at_rest;
    return joint;
}

void DrawnModel::move(ObjectPlace& to) {
    if (!model()) return;   // FIX (A): the original writes through null
    if (std::memcmp(&to.matrix(), &m_place.matrix(), sizeof(Matrix)) == 0) return;
    const float before = largest(m_place.m_scale);
    m_place = to;
    const float(&rows)[4][4] = m_place.m_matrix.rows;
    m_bounds.set_center({rows[0][3], rows[1][3], rows[2][3]});
    m_bounds.set_radius(canonical(largest(m_place.m_scale) / before * m_bounds.m_radius));
    model()->m40 = m_place.matrix();
}

void DrawnModel::set_scale(const Vector3& scale) {
    const Vector3 was = m_place.m_scale;
    const auto near = [](float a, float b) { return std::abs(a - b) < 0.001f; };
    if (!model() || (near(was.x, scale.x) && near(was.y, scale.y) && near(was.z, scale.z))) return;   // FIX (A): for no model
    m_place.take_scale(scale);
    m_bounds.set_radius(canonical(largest(scale) / largest(was) * m_bounds.m_radius));
    model()->m40 = m_place.matrix();
}

ModelInPass::ModelInPass() : m_item(new DrawnModel) { m_item->m_shown = true; }

void ModelInPass::step(float seconds) {
    if (m_on) {
        if (m_moved) {
            m_moved = false;
            m_item->move(m_place);
        }
        m_item->step(seconds);
        const float radius = m_bounds.m_radius;
        m_bounds = m_item->m_bounds;
        m_bounds.set_radius(radius);
    }
    m_item->m_settled = false;   // 0x0057E3C8
}

void ModelInPass::step_at_once(float seconds, bool hidden_too) {
    if (m_moved) m_item->move(m_place);                // m_moved stays: its pass moves it once more
    m_item->step_at_once(seconds, hidden_too);
    m_bounds.set_center(m_item->m_bounds.m_center);
}

void ModelInPass::set_place(const Vector3& place) {
    if (!m_place.move_to(place)) return;
    m_moved = true;
    m_item->move(m_place);
    m_bounds.set_center(place);
}

void ModelInPass::set_angles(const Vector3& angles) {
    if (m_place.turn_to(angles)) m_moved = true;
}

void ModelInPass::set_scale(const Vector3& scale) {
    if (!m_place.scale_to(scale)) return;
    m_moved = true;
    m_item->set_scale(scale);
}

void ModelInPass::set_on(bool on) {
    PassObject::set_on(on);
    if (m_steps) m_item->m_shown = on;
}

void ModelInPass::set_shown(bool shown) {
    if (m_shown == shown) return;
    m_shown = shown;
    if (m_layer) shown && m_on ? m_layer->m_objects->show(*this) : m_layer->m_objects->hide(*this);
    m_item->m_shown = shown;
}

void ModelInPass::make_ready(bool now) {
    m_seen = now;
    m_item->m_shown = now || !m_can_be_unseen;
    m_unseen = !now;
}

void ModelInPass::set_can_be_unseen(bool can) {
    if (m_can_be_unseen == can) return;
    m_can_be_unseen = can;
    if (!can) make_ready(true);
}

void ModelInPass::set_steps(bool steps) {
    if (m_steps == steps) return;
    m_steps = steps;
    if (m_layer) steps && m_on ? m_layer->m_objects->start_steps(*this) : m_layer->m_objects->stop_steps(*this);
}

void ModelInPass::set_sphere(const Bounds& given) {
    m_bounds.set_center(given.m_center);
    m_bounds.set_radius(given.m_radius);
}

// Its place is the model's own middle until it gets one. The original then takes a radius that the file names BSphereRadius; none of the game's has one.
void ModelInPass::show_file(resource::Resource* file) {
    m_item->show(file);
    m_bounds = m_item->m_bounds;
    m_item->m_shown = m_on;
    const Vector3 middle = m_bounds.m_center;
    set_place(middle);
}

}  // namespace msr::game
