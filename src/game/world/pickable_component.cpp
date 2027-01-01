#include "game/world/pickable_component.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/shared_effects.h"
#include "game/menus/ingame_menu.h"
#include "game/minimap/minimap.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/world/ability_component.h"
#include "game/world/audio_component.h"
#include "game/world/blocks.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CPickableComponent::s_class = a_class<CPickableComponent, CComponent>("CPickableComponent");
constinit CClass CPickableItemComponent::s_class = a_class<CPickableItemComponent, CPickableComponent>("CPickableItemComponent");
constinit CClass CPickableSuitComponent::s_class = a_class<CPickableSuitComponent, CPickableItemComponent>("CPickableSuitComponent");
constinit CClass CPickableSpringBallComponent::s_class = a_class<CPickableSpringBallComponent, CPickableItemComponent>("CPickableSpringBallComponent");

namespace {

using Text = char[MemoryStream::kText + 1];

const StringId& living_time() { static const StringId kIt("LivingTime"); return kIt; }

// The original's names for a level's list, unlike those in a level's file of blocks. In 0x003AD2F8
constexpr const char* kBlocks[kBlockKinds] = {"UNDEFINED", "POWERBEAM", "BOMB", "MISSILE", "SUPERMISSILE", "POWERBOMB", "SCREWATTACK", "WEIGHT", "BABYHATCHLING"};

// Whether the upright boxes of two entities meet. A number that is none doesn't part them. @ 0x005927BC, twice
bool touch(const CEntity& a, const CEntity& b) {
    const auto apart = [](float at, float whole, float other_at, float other_whole) {
        const float half = canonical(whole * 0.5f), other_half = canonical(other_whole * 0.5f);
        return canonical(at + half) < canonical(other_at - other_half) || canonical(at - half) > canonical(other_at + other_half);
    };
    const Vector3 its = a.place.place(), other = b.place.place();
    return !apart(its.x, a.mCC.x, other.x, b.mCC.x) && !apart(canonical(a.mD8 + its.y), a.mCC.y, canonical(b.mD8 + other.y), b.mCC.y) && !apart(its.z, a.mCC.z, other.z, b.mCC.z);
}

// A number among a part's fields. @ 0x005A4CDC
float number_of(const CComponent& part, const StringId& name) {
    const Field* const field = part.get_class()->field(name);
    if (!field) return 0;                            // FIX (A): the original goes on with what it finds
    const Value value = field->get(part);
    const float* const number = std::get_if<float>(&value);
    return number ? *number : 0;
}

}  // namespace

void CPickableComponent::declare(Declare<CPickableComponent>& d) { d.field<&CPickableComponent::m_effect>("m_sOnPickFX", "system/fx/generic/onpick.bcptl"); }

void CPickableComponent::set_params(MemoryStream& given) {
    CComponent::set_params(given);
    if (!given.has_more()) return;
    Text name;
    given.read_text(name);
    m_script_function = StringId(name);
}

void CPickableComponent::renew() {
    CComponent::renew();
    m_living_time = -1.0f;
    static const StringId kHums("generic/pickableammoloop.wav");
    if (!sound_is_heard(m_hums)) m_hums = sound_of(*entity, kHums, {.volume = 1, .near = 500, .far = 2000, .pitch = 1, .fade_in = 1, .loops = true});
}

void CPickableComponent::put_away() {
    fade_out();
    show_whole(1.0f);
}

void CPickableComponent::fade_out() { fade_sound_out(m_hums, 0.25f, 0); }

void CPickableComponent::show_whole(float alpha) {
    static const StringId kMaterial("Material");
    CComponent* const model = entity->way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    if (!drawn) return;
    float color[4] = {1, 1, 1, 1};
    drawn->mix_color(kMaterial, 0, color);
    color[3] = alpha;
    drawn->set_mix_color(kMaterial, 0, color);
}

void CPickableComponent::step(float delta) {
    CComponent::step(delta);
    CEntity* const player = game_entities().m_player.get();
    if (!player) return;
    if (const auto* const input = static_cast<const CInputComponent*>(player->way(Way::kInput)); input && input->m_is_deaf) return;
    if (touch(*entity, *player)) return taken(*player), fade_out();
    if (!(m_living_time > 0)) return;
    m_living_time = canonical(m_living_time - delta);
    if (std::bit_cast<int32_t>(m_living_time) <= std::bit_cast<int32_t>(1.0f)) show_whole(m_living_time <= 0 ? 0.0f : m_living_time);
    if (m_living_time <= 0) game_entities().delete_later(*entity), fade_out();
}

int32_t CPickableComponent::call(FunctionCall& given) {
    if (!given.m30 || given.function != living_time()) return CComponent::call(given);
    return given.arguments.read(&m_living_time, sizeof m_living_time) != 0;
}

void CPickableComponent::show_taken() { shared_effects().fire(m_effect, entity->place.place(), {0, 0, 0}, entity->drift_factor, {1, 1, 1}); }

void CPickableComponent::taken(CEntity& by) {
    if (CScriptComponent* const script = script_of(*entity)) {
        script->call_own("OnPickedUp");
        if (!m_script_function.empty()) script->call_any(m_script_function.c_str(), {by.name.c_str()});
    }
    script::call("CurrentScenario.OnPickedUp", {entity->name.c_str()});
    show_taken();
    go();
}

void CPickableComponent::go() { game_entities().delete_later(*entity); }

void CPickableItemComponent::declare(Declare<CPickableItemComponent>& d) {
    d.told<&CPickableItemComponent::take_item>("SetCustomParams", "sffbsss");
    d.field<&CPickableItemComponent::m_waits>("fTimeToCanBePicked", 0.0f);
}

void CPickableItemComponent::take_item(MemoryStream& given) {
    Text item, kind, other, part, text, function;
    float amount = 0, living = 0;
    uint8_t is_ability = 0;
    given.read_text(item);
    given.read(&amount, sizeof amount);
    given.read(&living, sizeof living);
    for (char* const each : {kind, other, part, text, function}) given.read_text(each);
    given.read(&is_ability, 1);
    m_item = StringId(item), m_amount = amount, m_living_time = living;
    m_kind = !std::strcmp(kind, "Tank") ? Other::kAsMuch : !std::strcmp(kind, "Full") ? Other::kFull : !std::strcmp(kind, "Custom") ? Other::kCustom : Other::kNone;
    m_other = StringId(other), m_part = StringId(part);
    m_function = String(function), m_text = String(text);
    m_is_ability = is_ability != 0;
    m_is_item = m_part.empty();
    const auto flag = [&given](bool& to) {
        uint8_t value = 0;
        if (given.has_more()) given.read(&value, 1), to = value != 0;
    };
    flag(m_has_message);
    flag(m_marks_itself);
    if (given.has_more()) given.read_text(other);    // +0xD0
    if (given.has_more()) given.read(&m_custom, sizeof m_custom);
    m_was_given = false;
}

void CPickableItemComponent::set_scenario_params(MemoryStream& given) {
    CPickableComponent::set_scenario_params(given);
    if (!given.has_more()) return;
    Text kind, cover;
    int32_t number = 0;                              // nothing is done with it
    given.read_text(kind);
    given.read(&number, sizeof number);
    given.read_text(cover);
    const auto at = std::find_if(std::begin(kBlocks), std::end(kBlocks), [&kind](const char* each) { return !std::strcmp(each, kind); });
    if (at != std::end(kBlocks)) m_hidden_by = BlockKind(at - std::begin(kBlocks));
    m_cover = StringId(cover);
}

void CPickableItemComponent::renew() {
    CPickableComponent::renew();
    m_seconds = 0;
}

bool CPickableItemComponent::is_kept_by_having_it() const { return !m_marks_itself && m_is_ability && m_is_item && !m_item.empty(); }

void CPickableItemComponent::pre_begin_play() {
    m_kept_as = StringId((std::string("entity_") + entity->name.c_str() + "_enabled").c_str());
    if (is_kept_by_having_it() || m_hidden_by == BlockKind::kUndefined || !g_level_blocks) return;   // FIX (A): without a level's blocks the original reads through null
    m_block = g_level_blocks->hide_item(m_hidden_by, entity->place.place(), m_cover);
}

void CPickableItemComponent::begin_play() {
    if (g_game) player_is_reset(g_game->m_board);
}

void CPickableItemComponent::entered(ScenarioEntities& to) {
    if (m_hidden_by == BlockKind::kUndefined) return;
    to.m_hidden_items.push_back(this);
    if (m_block) g_level_blocks->turn(*m_block->m_group, true);
    else if (!m_cover.empty()) turn_scenery_at_once(m_cover, false);
}

void CPickableItemComponent::left(ScenarioEntities& from) {
    if (m_hidden_by == BlockKind::kUndefined) return;
    std::erase(from.m_hidden_items, this);
    if (m_block && g_level_blocks) g_level_blocks->turn(*m_block->m_group, false);   // FIX (A): the level's blocks may be gone before it
}

void CPickableItemComponent::stop_hiding() {
    if (ScenarioEntities* const of = entity->group ? entity->group : game_entities().m_scenario) std::erase(of->m_hidden_items, this);
}

void CPickableItemComponent::uncover() {
    if (g_game) g_game->m_board.set(section_of_level(), StringId((std::string(entity->name.c_str()) + "_unveiled").c_str()), true);
    if (g_minimap) g_minimap->item_is_uncovered(entity->place.place());
    entity->show(true);
    entity->turn(true);
}

// One that was taken before is gone, and one that was seen before is no longer behind its block.
void CPickableItemComponent::player_is_reset(Blackboard& kept) {
    if (is_kept_by_having_it()) return;
    bool was_taken = false, was_seen = false;
    kept.get(section_of_level(), m_kept_as, &was_taken);
    kept.get(section_of_level(), StringId((std::string(entity->name.c_str()) + "_unveiled").c_str()), &was_seen);
    if (m_hidden_by != BlockKind::kUndefined) {
        if (was_taken || was_seen) {
            stop_hiding();
            if (m_block && g_level_blocks) g_level_blocks->set_state(*m_block, BlockState::kBroken, true);
        } else {
            entity->show(false);
        }
    }
    if (was_taken || (m_hidden_by != BlockKind::kUndefined && !was_seen)) entity->turn(false);
}

void CPickableItemComponent::step(float delta) {
    m_seconds = canonical(m_seconds + delta);
    if (m_waits > 0 && m_seconds < m_waits) return;
    if (!m_was_taken) return CPickableComponent::step(delta);
    if (!m_was_given) give();
    vanish();
}

int32_t CPickableItemComponent::call(FunctionCall& given) {
    static const StringId kItem("GetInventoryItemID"), kAmount("GetInventoryItemAmount");
    if (given.m30 || (given.function != kItem && given.function != kAmount)) return CPickableComponent::call(given);
    given.arguments.move_to(0);
    if (given.function == kAmount) return given.arguments.write(&m_amount, sizeof m_amount) != 0;
    return given.arguments.write(m_item.c_str(), uint32_t(std::strlen(m_item.c_str())) + 1) != 0;
}

bool CPickableItemComponent::player_has_it() const {
    const CEntity* const player = game_entities().m_player.get();
    const auto* const items = player ? static_cast<const CInventoryComponent*>(player->way(Way::kInventory)) : nullptr;
    return items && items->has(m_item);
}

// Of an item that isn't there yet the amount counts whatever is known of it: a negative one is what she can't use yet.
void CPickableItemComponent::give() {
    static const StringId kGame("GAME"), kProgress("GAME_PROGRESS");
    m_was_given = true;
    CEntity* const player = game_entities().m_player.get();
    if (!player) return;                             // FIX (A): the original reads through null
    if (m_is_item) {
        auto* const items = static_cast<CInventoryComponent*>(player->way(Way::kInventory));
        if (items && !m_item.empty() && (std::bit_cast<uint32_t>(m_amount) & 0x7FFFFFFF) > 0x34000000) {
            const float has = items->amount(m_item);
            if (m_is_ability || has > 0) {
                if (m_is_ability) items->set(m_item, canonical(std::fabs(has) + m_amount));
                else items->add(m_item, m_amount);
                if (m_kind == Other::kFull) items->set(m_other, items->amount(m_item));
                else if (m_kind != Other::kNone) items->add(m_other, m_kind == Other::kAsMuch ? m_amount : m_custom);
            } else {
                items->set(m_item, canonical(has - m_amount));      // and nothing of the other
            }
        }
    } else if (CComponent* const part = player->part(m_part)) {
        const float now = canonical(m_amount + number_of(*part, m_item));
        set_by_name(*part, m_item, now);
        if (m_kind == Other::kFull) set_by_name(*part, m_other, now);
        else if (m_kind == Other::kAsMuch) set_by_name(*part, m_other, canonical(m_amount + number_of(*part, m_other)));
    }
    if (m_function.length()) script::call(m_function.c_str(), {player->name.c_str()});
    if (CAbilityComponent* const its = abilities_of(*player)) its->choose_any();
    script::call("guicallbacks.OnPlayerReinit");
    if (auto* const menu = static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())) menu->m_new_item = m_item;   // 0x0048EA6C. FIX (A): without the menu the original writes through null
    Blackboard& board = g_game->m_board;
    if (!m_is_ability) {
        const StringId* const area = g_minimap ? g_minimap->area() : nullptr;   // whose first level counts for all of its levels
        const StringId steps((std::string((area ? *area : g_game->m_scenario).c_str()) + "_PROGRESS").c_str());   // FIX (A): without a map the original reads through null
        int32_t now = 0, most = 0;
        board.get(kGame.hash(), steps, &now);
        board.set(kGame.hash(), steps, ++now);
        board.get(kProgress.hash(), steps, &most);
        if (now > most) board.set(kProgress.hash(), steps, now);
    }
    if (!is_kept_by_having_it()) board.set(section_of_level(), m_kept_as, true);
    if (g_minimap) g_minimap->item_is_taken(entity->place.place());
    if (m_is_ability) g_game->keep(String("AfterNewAbilityAcquired"), String(""), {});
}

void CPickableItemComponent::vanish() {
    if (m_hidden_by != BlockKind::kUndefined) {
        stop_hiding();
        entity->turn(true);
        entity->show(false);
    } else {
        entity->turn(false);
        game_entities().delete_later(*entity);
    }
}

// With a message, that does it for an ability as it closes, and for a tank the next step, as play goes on.
void CPickableItemComponent::give_and_go() {
    if (m_has_message) return;
    if (!m_was_given) give();
    vanish();
}

void CPickableItemComponent::give_once() {
    if (!m_was_given) give();
}

void CPickableItemComponent::taken(CEntity& by) {
    m_was_taken = true;
    give_and_go();
    CPickableComponent::taken(by);
    CIngameMenu* const menu = g_game ? static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr;
    if (!menu || !m_has_message) return;             // FIX (A): without the menu the original reads through null
    if (m_is_ability) {
        menu->m_message.give_at_end(*entity);
        menu->m_message.tell_ability(m_text, String("guicallbacks.GoToStateItemStatus"), false, true);
    } else {
        const std::string key = m_text.c_str() ? m_text.c_str() : "";
        menu->m_message.tell_tank(String((key + "#|" + key + "_DESCRIPTION").c_str()), String("guicallbacks.OnPickableItemHide"));
    }
}

void CPickableSuitComponent::declare(Declare<CPickableSuitComponent>& d) { d.function<&CPickableSuitComponent::item_ends>("OnItemEnd"); }

// Whether it has a message counts for nothing. The picture goes white, and comes back at once.
void CPickableSuitComponent::give_and_go() {
    constexpr float kWhite[3] = {1, 1, 1}, kAlpha = 0.25f;
    give_once();
    g_game->m_first_fade.fade_out(0.45f, kAlpha, kWhite, true);
    g_game->m_first_fade.fade_in(0.1f, 2.0f, kAlpha, kWhite);
}

bool CPickableSuitComponent::item_ends() {
    entity->turn(false);
    return true;
}

void CPickableSpringBallComponent::player_is_reset(Blackboard& kept) {
    static const StringId kPosition("SpringBallPosition");
    CPickableItemComponent::player_is_reset(kept);
    if (!m_item.empty() && (std::bit_cast<uint32_t>(m_amount) & 0x7FFFFFFF) > 0x34000000 && player_has_it()) entity->turn(false);
    Vector3 at = entity->place.place();
    if (!g_game->m_board.get(section_of_level(), kPosition, &at)) return;
    entity->place.put_at(at);
    entity->was_placed = true;
}

}  // namespace msr::game
