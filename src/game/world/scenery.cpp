#include "game/world/scenery.h"

#include <algorithm>
#include <utility>

#include "game/graphics/model_in_pass.h"
#include "game/math/matrix.h"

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

    if (all_there) add_groups(file, places);
    turn(StringId("sg_ALWAYS_ENABLED"), true);   // @ 0x007663D0. Only as much as one call does
    g_large_items->m_on = true;                  // 0x001D4F3C, which also clears m_left_out in every thing
}

Scenery::~Scenery() {
    for (PoolItem* const place : m_places) g_large_items->give_back(*place);
    for (Named& one : m_models) m_layer.remove(&one.model->m_object);
    m_layer.m_first_items = 0;
}

ModelInPass* Scenery::add(const StringId& name, const std::string& file, const std::string& textures) {
    std::unique_ptr<HeldModel> held(make_held_model(StringId(file.c_str()), StringId(textures.c_str())));
    if (!held) return nullptr;
    m_layer.add(&held->m_object);
    m_models.push_back({name.hash(), std::move(held)});
    return &m_models.back().model->m_object;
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

Scenery::Turned Scenery::turn(const Group* group, bool on, const Group* staying) {   // @ 0x001E8648
    if (!group) return Turned::kNoGroup;
    if (m_ready) {
        size_t at = 0;   // in what stays: both lists go by kind, then by id
        for (const Member& one : group->members) {
            if (staying) {
                const std::vector<Member>& others = staying->members;
                const auto before = [&one](const Member& other) { return std::pair(other.file.kind, other.file.id) < std::pair(one.file.kind, one.file.id); };
                while (at < others.size() && before(others[at])) ++at;
                if (at < others.size() && others[at].file.kind == one.file.kind && others[at].file.id == one.file.id) continue;
            }
            m_turning.push_back({&one, on});
        }
        m_ready = false;
    }
    if (!turn_some()) return Turned::kNotYet;
    m_ready = true;
    return Turned::kDone;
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
    const auto model = std::find_if(m_models.begin(), m_models.end(), [&](const Named& named) { return named.name == one.member->file.id; });
    if (model != m_models.end()) model->model->m_object.set_on(one.on);
}

}  // namespace msr::game
