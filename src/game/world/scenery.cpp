#include "game/world/scenery.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>

#include "game/graphics/light_file.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_motion.h"
#include "game/graphics/shader_list.h"
#include "game/math/matrix.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/model_file.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

Scenery::Scenery(SceneLayer& layer, const SceneryFile& file, const std::string& data, const std::string& level, const std::string& scenario) : m_layer(layer) {
    const std::string models = data + "maps/levels/" + level + "/" + scenario + "/models/";
    for (const SceneryFile::Model& one : file.models) {
        ModelInPass* const model = add(one.name, models + one.name.c_str() + ".bcmdl", models + "textures/");
        if (!model) continue;
        model->set_shown(one.shown);
        model->set_on(true);
        model->step(0.1f);
        model->set_on(false);
        if (!model->m_item->moves()) model->set_steps(false);
    }

    std::vector<PoolItem*> places;   // those that the groups count through
    bool all_there = true;
    for (const SceneryFile::Repeated& one : file.repeated) {
        const std::string folder = data + "maps/objects/" + one.name.c_str() + "/";
        ModelInPass* const model = add(one.name, folder + one.name.c_str() + ".bcmdl", folder + "textures/");
        if (!model) {
            all_there = false;
            continue;
        }
        model->set_shown(false);
        model->set_on(false);
        model->m_item->set_in_pool(true);
        for (const SceneryFile::Place& at : one.places)
            if (PoolItem* const place = g_large_items->take(*model->m_item, place_turn_and_scale(at.at, at.angles, at.scale), false)) places.push_back(place);
    }
    m_places = places;
    m_layer.m_first_items = uint32_t(m_places.size());

    add_lights(file.lights, StringId((data + "maps/levels/" + level + "/" + scenario + "/" + scenario + ".bclgt").c_str()));

    if (all_there) add_groups(file, places);
    turn(StringId("sg_ALWAYS_ENABLED"), true);   // @ 0x007663D0. Only as much as one call does
    m_layer.leave_out(false);
}

Scenery::~Scenery() {
    for (PoolItem* const place : m_places) g_large_items->give_back(*place);
    for (const Named& one : m_names) m_layer.remove(one.thing);
    m_layer.m_first_items = 0;
    m_lights.clear();
    if (m_light_file) m_light_file->manager().give_back(m_light_file);
}

ModelInPass* Scenery::add(const StringId& name, const std::string& file, const std::string& textures) {
    std::unique_ptr<HeldModel> held(make_held_model(StringId(file.c_str()), StringId(textures.c_str())));
    if (!held) return nullptr;
    add(name, held->m_object);
    m_models.push_back(std::move(held));
    return &m_models.back()->m_object;
}

void Scenery::add(const StringId& name, PassObject& thing) {
    m_layer.add(&thing);
    m_names.push_back({name.hash(), &thing});
}

void Scenery::add_lights(const std::vector<SceneryFile::Light>& wanted, const StringId& path) {
    resource::Resource* const from = g_shader_list->resources().load(path, resource::Group::Graphics, resource::kLights);
    if (!from) return;
    const auto* const graphics = dynamic_cast<const resource::GraphicsResource*>(from);
    std::vector<const resource::FileLight*> lights;   // of one name the first
    if (graphics && graphics->lights())
        for (const resource::FileLight& one : graphics->lights()->lights())
            if (one.kind >= kDirectionLight && one.kind <= kPointLight &&
                std::none_of(lights.begin(), lights.end(), [&](const resource::FileLight* other) { return std::strcmp(other->name, one.name) == 0; }))
                lights.push_back(&one);

    const auto make = [&](const resource::FileLight& one, const StringId& name) -> LightInPass& {
        LightInPass& light = *m_lights.emplace_back(std::make_unique<LightInPass>());
        light.set_shape(one.kind == kDirectionLight ? LightInPass::kDirection : one.kind == kSpotLight ? LightInPass::kSpot : LightInPass::kPoint);
        // What it shows is looked up by its name: the file's first light of that name, also of a kind that is passed over.
        const auto& all = graphics->lights()->lights();
        show_light(light, *std::find_if(all.begin(), all.end(), [&](const resource::FileLight& other) { return std::strcmp(other.name, one.name) == 0; }));
        add(name, light);
        light.set_steps(true);
        return light;
    };
    if (wanted.empty())   // all of them, on from the start and for good: without a name no group finds them
        for (const resource::FileLight* const one : lights) make(*one, StringId()).step(0);
    for (const SceneryFile::Light& one : wanted) {
        const auto found = std::find_if(lights.begin(), lights.end(), [&](const resource::FileLight* light) { return light && one.name == StringId(light->name); });
        if (found == lights.end()) continue;
        LightInPass& light = make(**found, one.name);
        *found = nullptr;   // a second one of the name isn't found
        DrawnLight& item = *light.m_item;
        item.m_corner_strength_first = item.light()->m_corner_strength = one.strengths[0];
        item.m_pixel_strength_first = item.light()->m_pixel_strength = one.strengths[1];
        light.set_on(true);
        light.step(0);
        light.set_on(false);
        item.m_pulse = one.pulse;
        std::copy(std::begin(one.pulse_numbers), std::end(one.pulse_numbers), item.m5C);
        item.m_pulse_speed = one.pulse_numbers[0], item.m_pulse_from = one.pulse_numbers[1], item.m_pulse_to = one.pulse_numbers[2], item.m_pulse_rest = one.pulse_numbers[3];
        item.light()->m_at_corners = item.light()->m_kind == kPointLight ? one.flags[1] : 0;
    }
    if (m_lights.empty())
        from->manager().give_back(from);
    else
        m_light_file = from;
}

void Scenery::add_groups(const SceneryFile& file, const std::vector<PoolItem*>& places) {
    m_groups.reserve(file.groups.size());
    for (const SceneryFile::Group& one : file.groups) {
        Group& group = m_groups.emplace_back();
        group.name = one.name.hash();
        for (const SceneryFile::Member& member : one.members) {
            const bool by_place = member.kind == SceneryFile::kRepeated;
            if (by_place ? member.id < places.size() : member.id != ~0u) group.members.push_back({member, by_place ? places[member.id] : nullptr});
        }
    }
}

const Scenery::Group* Scenery::find(const StringId& name) const {
    const auto at = std::find_if(m_groups.rbegin(), m_groups.rend(), [&](const Group& group) { return group.name == name.hash(); });
    return at == m_groups.rend() ? nullptr : &*at;
}

Scenery::Turned Scenery::turn(const StringId& group, bool on) { return turn(find(group), on, nullptr); }
Scenery::Turned Scenery::turn(const StringId& group, bool on, const StringId& staying) { return turn(find(group), on, find(staying)); }

// Both lists go by kind, then by id.
template <class Each>
void Scenery::each_not_in(const Group& group, const Group* other, Each&& each) {
    const auto key = [](const Member& one) { return std::pair(one.file.kind, one.file.id); };
    size_t at = 0;
    for (const Member& one : group.members) {
        if (other) {
            while (at < other->members.size() && key(other->members[at]) < key(one)) ++at;
            if (at < other->members.size() && key(other->members[at]) == key(one)) continue;
        }
        each(one);
    }
}

void Scenery::add_differing(const StringId& first, const StringId& second, bool of_second, std::vector<uint32_t>& names) const {
    const Group *const its = find(of_second ? second : first), *const other = find(of_second ? first : second);
    if (its) each_not_in(*its, other, [&](const Member& one) { if (!one.place) names.push_back(one.file.id); });
}

void Scenery::set_light_strength(uint32_t name, float strength) {
    for (const Named& one : m_names)
        if (auto* const light = one.name == name ? dynamic_cast<LightInPass*>(one.thing) : nullptr) {
            if (light->m_item->light()) light->m_item->light()->m_strength = strength;   // FIX (A): the original writes through null. docs/fixes.md
            return;
        }
}

void Scenery::have_light_follow(uint32_t name, const ModelObject* model, const StringId& material, uint32_t color) {
    const auto named = std::find_if(m_names.begin(), m_names.end(), [&](const Named& one) { return one.name == name && dynamic_cast<LightInPass*>(one.thing); });
    if (named == m_names.end()) return;
    DrawnLight& light = *static_cast<LightInPass*>(named->thing)->m_item;
    if (!model) return light.follow(nullptr, nullptr);
    const int32_t found = model->find_material(material);
    if (found >= 0 && color < 3) light.follow(model, model->m_materials[size_t(found)].m_mix[color] + 3);   // FIX (A): the original takes what lies behind the third color
}

const float* Scenery::color_of(const StringId& model, const StringId& material, uint32_t color) const {
    for (const Named& one : m_names) {
        const auto* const its = one.name == model.hash() ? dynamic_cast<const ModelInPass*>(one.thing) : nullptr;
        const ModelObject* const object = its && its->m_item ? its->m_item->model() : nullptr;
        if (!object) continue;
        const int32_t found = object->find_material(material);
        return found >= 0 && color < 3 ? object->m_materials[size_t(found)].m_mix[color] : nullptr;   // FIX (A): the original takes what lies behind the third color
    }
    return nullptr;
}
void Scenery::leave_out(const StringId& name, bool out, bool again) {
    const auto named = std::find_if(m_names.begin(), m_names.end(), [&](const Named& one) { return one.name == name.hash(); });
    if (named == m_names.end()) return;
    const auto* const its = dynamic_cast<const ModelInPass*>(named->thing);
    if (ModelObject* const object = again && its && its->m_item ? its->m_item->model() : nullptr) object->animate_materials_again();
    named->thing->m_left_out = out;
}
void Scenery::turn_thing(const StringId& name, bool on) {
    const auto named = std::find_if(m_names.begin(), m_names.end(), [&](const Named& one) { return one.name == name.hash(); });
    if (named != m_names.end()) named->thing->set_on(on);
}

void Scenery::animate(const StringId& model, const LoadedAnimation& by) {
    for (const Named& one : m_names) {
        const auto* const its = one.name == model.hash() ? dynamic_cast<const ModelInPass*>(one.thing) : nullptr;
        if (!its) continue;
        AnimationPlayer* const player = its->m_item->m_motion ? its->m_item->m_motion->m_player : nullptr;
        if (!player) return;                         // FIX (A): the original reads through null for one whose file has no animation
        if (player->m_main && by.m_resource) player->m_main->play(0.0f, by.m_object.get());
        player->m_starts_over = true;
        return;
    }
}

Scenery::Turned Scenery::turn(const Group* group, bool on, const Group* staying) {   // @ 0x001E8648
    if (!group) return Turned::kNoGroup;
    if (m_ready) {
        each_not_in(*group, staying, [&](const Member& one) { m_turning.push_back({&one, on}); });
        m_ready = false;
    }
    if (!turn_some()) return Turned::kNotYet;
    m_ready = true;
    return Turned::kDone;
}

// It leaves m_ready alone: the group that was being turned isn't listed again by its next call, which is done at once.
void Scenery::turn_at_once(const StringId& name, bool on) {
    const Group* const group = find(name);
    if (!group) return;
    while (!m_turning.empty()) turn_some();
    for (const Member& one : group->members) m_turning.push_back({&one, on});
    while (!m_turning.empty()) turn_some();
}

bool Scenery::is_on(const StringId& name) const {
    const Group* const group = find(name);
    return group && std::ranges::all_of(group->members, [this](const Member& one) {
        if (one.place) return one.place->m_used_index >= 0;
        const auto named = std::find_if(m_names.begin(), m_names.end(), [&](const Named& other) { return other.name == one.file.id; });
        return named != m_names.end() && named->thing->m_on;
    });
}

bool Scenery::turn_some() {
    const size_t share = std::max<size_t>(m_turning.size() / 3, 0x100) - 1;
    for (const size_t end = std::min(m_turning.size(), m_turned + share); m_turned < end; ++m_turned) turn(m_turning[m_turned]);
    if (m_turned < m_turning.size()) return false;
    m_turning.clear();
    m_turned = 0;
    return true;
}

void Scenery::turn(const Turning& one) {
    if (one.member->place) return g_large_items->turn(*one.member->place, one.on);
    const auto named = std::find_if(m_names.begin(), m_names.end(), [&](const Named& other) { return other.name == one.member->file.id; });
    if (named != m_names.end()) named->thing->set_on(one.on);
}

}  // namespace msr::game
