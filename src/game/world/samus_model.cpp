#include "game/world/samus_model.h"

#include <algorithm>
#include <cstring>

#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/shader_list.h"
#include "game/reflection/declare.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "game/world/actor_class.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/texture_folders.h"

namespace msr::game {

constinit CClass CMultiModelUpdaterComponent::s_class = a_class<CMultiModelUpdaterComponent, CModelUpdaterComponent>("CMultiModelUpdaterComponent");
constinit CClass CSamusModelUpdaterComponent::s_class = a_class<CSamusModelUpdaterComponent, CMultiModelUpdaterComponent>("CSamusModelUpdaterComponent");

// @ 0x00402838
void CMultiModelUpdaterComponent::declare(Declare<CMultiModelUpdaterComponent>& d) {
    using C = CMultiModelUpdaterComponent;
    d.property<&C::alias, &C::set_alias>("sModelAlias", "");
    d.function<&C::set_corner_lights>("SetVertexLightsEnabled");
}

// @ 0x00404DE0
void CSamusModelUpdaterComponent::declare(Declare<CSamusModelUpdaterComponent>& d) {
    d.function<&CSamusModelUpdaterComponent::update_gun_color>("UpdateCurrentPrimaryWeaponColor");
}

namespace {

using Text = char[MemoryStream::kText + 1];

}  // namespace

CMultiModelUpdaterComponent::~CMultiModelUpdaterComponent() {
    for (const Model& one : m_models)
        if (one.resource && one.alias.hash() != m_alias.hash()) one.resource->manager().give_back(one.resource);
}

void CMultiModelUpdaterComponent::add_model(const char* alias, const char* file, const char* second) {
    if (!g_shader_list || std::any_of(m_models.begin(), m_models.end(), [alias](const Model& one) { return one.alias == alias; })) return;
    resource::ResourceManager& resources = g_shader_list->resources();
    const TextureFolders folders(resources, file, second);
    resource::Resource* resource = resources.load(StringId(file), resource::Group::Graphics, 9);
    // FIX (A): a file that isn't a model's is none. The original goes on with null.
    if (const auto* const its = dynamic_cast<const resource::GraphicsResource*>(resource); resource && !(its && its->model())) resources.give_back(resource), resource = nullptr;
    m_models.push_back({String(alias), StringId(file), resource});
}

bool CMultiModelUpdaterComponent::use_model(const char* alias) {
    if (m_alias == alias) return false;
    for (const Model& one : m_models)
        if (one.alias == alias) {
            if (!show(one)) return false;
            m_alias.set(one.alias.c_str());
            return true;
        }
    return false;
}

// What the model has of the file's uses is the one from its loading, so that is left out when it is given back at the end.
bool CMultiModelUpdaterComponent::show(const Model& one) {
    if (!one.resource || !g_frame_drawing) return false;             // FIX (A): nothing without a scene, where the original reads through null
    if (!m_held) {
        m_held = hold_model(one.resource);
        one.resource->drop_use();
        stand();
    } else {
        if (one.file.hash() == m_held->m_file->name()) return false;
        m_held->change_model(one.resource);
    }
    m_held->m_object.m_item->set_corner_lights(m_corner_lights);
    model_changed(one.alias.c_str());
    return true;
}

void CMultiModelUpdaterComponent::set_corner_lights(bool on) {
    if (m_corner_lights == on) return;
    m_corner_lights = on;
    if (m_held) m_held->m_object.m_item->set_corner_lights(on);      // FIX (A): the original reads through null
}

// "LoadModel" does nothing here.
int32_t CMultiModelUpdaterComponent::call(FunctionCall& given) {
    static const StringId kLoad("LoadModel"), kAdd("AddModel");
    if (given.function == kLoad) return 1;
    if (given.function != kAdd) return CModelUpdaterComponent::call(given);
    Text alias, file = "", second = "";
    given.arguments.read_text(alias);
    if (given.arguments.has_more()) given.arguments.read_text(file);
    if (given.arguments.has_more()) given.arguments.read_text(second);
    add_model(alias, file, second);
    return 1;
}

void CSamusModelUpdaterComponent::start() {
    static constexpr struct { const char *alias, *samus, *ball, *fusion_samus, *fusion_ball; } kSuits[] = {
        {"Default", "actors/characters/samus/models/samuspower.bcmdl", "actors/characters/morphball/models/morphballpower.bcmdl",
         "actors/characters/samusfusion/models/samusfpower.bcmdl", "actors/characters/morphballfusion/models/morphballfpower.bcmdl"},
        {"Varia", "actors/characters/samus/models/samusvaria.bcmdl", "actors/characters/morphball/models/morphballvaria.bcmdl",
         "actors/characters/samusfusion/models/samusfvaria.bcmdl", "actors/characters/morphballfusion/models/morphballfvaria.bcmdl"},
        {"Gravity", "actors/characters/samus/models/samusgravity.bcmdl", "actors/characters/morphball/models/morphballgravity.bcmdl",
         "actors/characters/samusfusion/models/samusfgravity.bcmdl", "actors/characters/morphballfusion/models/morphballfgravity.bcmdl"},
    };
    const bool is_samus = std::strstr(entity->actor_class->name.c_str(), "samus") != nullptr;
    for (const auto& suit : kSuits) add_model(suit.alias, g_game->m_fusion ? (is_samus ? suit.fusion_samus : suit.fusion_ball) : (is_samus ? suit.samus : suit.ball), "");
    choose_model();
}

void CSamusModelUpdaterComponent::choose_model() {
    static const StringId kGravity("ITEM_GRAVITY_SUIT"), kVaria("ITEM_VARIA_SUIT");
    if (m_follows_suit) {
        if (const CInventoryComponent* const its = items_for(*entity)) use_model(its->amount(kGravity) > 0 ? "Gravity" : its->amount(kVaria) > 0 ? "Varia" : "Default");
    }
    update_gun_color();
}

void CSamusModelUpdaterComponent::model_changed(const char* alias) {
    static const StringId kModel("MODELUPDATER");
    const EntityLists& lists = game_entities();
    if (lists.m_first_player.get() == entity)
        if (const CEntity* const ball = lists.m_second_player.get())
            if (auto* const its = dynamic_cast<CSamusModelUpdaterComponent*>(ball->part(kModel))) its->use_model(alias);
    update_gun_color();
}

void CSamusModelUpdaterComponent::mix_suit_colors(const float (&one)[4], const float (&two)[4], float seconds) {
    static const StringId kMaterials[] = {StringId("MP_SamusMtl00_00"), StringId("MP_SamusMtl00_01"), StringId("MP_SamusMtl00_02"), StringId("MP_SamusMtl00_11"),
                                          StringId("MP_SamusMtl00_12"), StringId("MP_SamusMtl00_21"), StringId("MP_SamusMtl00_22"), StringId("MP_SamusMtl00_31")};
    DrawnModel* const drawn = drawn_model();
    if (!drawn) return;
    for (const StringId& each : kMaterials) {
        if (seconds > 0) drawn->change_mix_color(each, 1, one, seconds), drawn->change_mix_color(each, 2, two, seconds);
        else drawn->set_mix_color(each, 1, one), drawn->set_mix_color(each, 2, two);
    }
}

// Of the gun that a cutscene or its own actor file names, or of the one that the player has chosen.
void CSamusModelUpdaterComponent::update_gun_color() {
    const CEntity* const samus = game_entities().m_first_player.get();
    const auto* const guns = samus ? dynamic_cast<const CGunComponent*>(samus->way(Way::kGun)) : nullptr;   // FIX (A): the original reads through null without the part
    if (!guns) return;
    const CGun* const gun = m_gun.empty() ? guns->m_gun : dynamic_cast<const CPrimaryGun*>(guns->gun_of(m_gun));
    if (gun) color_cannon(this, gun->m_color);
}

int32_t CSamusModelUpdaterComponent::call(FunctionCall& given) {
    static const StringId kGun("SetGunColor"), kSelect("SelectModel");
    if (given.function != kGun && given.function != kSelect) return CMultiModelUpdaterComponent::call(given);
    Text name;
    given.arguments.read_text(name);
    if (given.function == kGun) {
        m_gun = StringId(name);
        update_gun_color();
    } else {
        use_model(name);
        m_follows_suit = false;
    }
    return 1;
}

}  // namespace msr::game
