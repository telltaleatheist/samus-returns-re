// Our side of tests/world/pulse_shows.py. stdin: a request to a line; stdout: what the Scan Pulse keeps of the blocks that it shows, its pictures and its effects, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/space.h"
#include "game/engine/fades.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/picture_pool.h"
#include "game/graphics/scene.h"
#include "game/graphics/shared_effects.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/ability_component.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/blocks.h"
#include "game/world/cutscene.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/pickable_component.h"
#include "game/world/scanning_pulse.h"
#include "game/world/scenario_entities.h"
#include "game/world/sub_areas.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

bool spins[2]{};                                     // she, and the ball
CEntity* whom[2]{};
std::vector<HeldEffect*> effects;                    // her charge, and those that the scripts name
std::string taken;                                   // what was asked for
bool has_effects = true;

// What only the ability itself reaches.
template <auto kLay, auto kShow, auto kNear, auto kPlace>
struct Reached {
    friend void lay_on(CAbilityScanningPulse& its, HeldEffect* effect, CEntity* on) { (its.*kLay)(effect, on); }
    friend void show_blocks(CAbilityScanningPulse& its) { (its.*kShow)(); }
    friend bool is_near(const CAbilityScanningPulse& its, const Block& block) { return (its.*kNear)(block); }
    friend const SubAreaState*& area_now(SubAreas& of) { return const_cast<const SubAreaState*&>(of.*kPlace); }
};
void lay_on(CAbilityScanningPulse& its, HeldEffect* effect, CEntity* on);
void show_blocks(CAbilityScanningPulse& its);
bool is_near(const CAbilityScanningPulse& its, const Block& block);
const SubAreaState*& area_now(SubAreas& of);
}  // namespace

// A pulse whose states do nothing as they begin.
struct Pulse : CAbilityScanningPulse {
    using CAbilityScanningPulse::CAbilityScanningPulse;
    void begin_unavailable() override {}
    void begin_charging() override {}
    void end_charging() override {}
    void begin_active() override {}
    void state(uint32_t number) { m_states.ask(*this, number); }
};

namespace {
template struct Reached<&CAbilityScanningPulse::lay_on, &CAbilityScanningPulse::show_blocks, &CAbilityScanningPulse::is_near, &SubAreas::m_now>;

template <auto kFollowers>
struct ReachedToo {
    friend void say_followers(const CFXComponent& of) {
        for (const auto* const each : of.*kFollowers)
            std::printf("goes %d with %d %s %x %x %x\n", int(std::ranges::find(effects, each->m_effect) - effects.begin()), each->m_whom.get() == whom[1], each->m_joint.c_str(), std::bit_cast<uint32_t>(each->m_at.x),
                        std::bit_cast<uint32_t>(each->m_at.y), std::bit_cast<uint32_t>(each->m_at.z));
    }
};
void say_followers(const CFXComponent& of);
template struct ReachedToo<&CFXComponent::m_followers>;

template <auto kPlays>
struct ReachedLast {
    friend void cutscene_plays(Cutscenes& of, bool on) { of.*kPlays = on; }
};
void cutscene_plays(Cutscenes& of, bool on);
template struct ReachedLast<&Cutscenes::m_plays>;
}  // namespace

// In place of the game's, which would need her actions.
bool msr::game::action_has(const CEntity& entity, const char* tag) { return std::string(tag) == "Spin Jump" && spins[&entity == whom[1]]; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

// The pulse's pictures without a texture, in no pass.
HeldBillboards::~HeldBillboards() = default;
HeldBillboards* msr::game::hold_billboards(const StringId&, int32_t) {
    auto* const held = new HeldBillboards;
    held->m_object.m_item->make_material();
    return held;
}

namespace msr::game {
EffectPool::~EffectPool() = default;
SharedEffects::~SharedEffects() = default;
void SharedEffects::make_ahead(const StringId&, uint32_t, bool) {}
void SharedEffects::drop(const StringId&) {}
void SharedEffects::step() {}
void SharedEffects::end_all() {}
HeldEffect* SharedEffects::fire(const StringId&, const Vector3&, const Vector3&, float, const Vector3&) { return nullptr; }
HeldEffect* SharedEffects::take(const StringId& name, bool, EffectKind) {
    taken += std::string("takes ") + name.c_str() + "\n";
    if (!has_effects) return nullptr;
    auto* const its = new HeldEffect;
    its->m_marks = kNoPass;
    static_cast<EffectInPass&>(its->m_object).m_item->m_drawn = std::calloc(1, sizeof(ParticleSystem));
    its->m_object.m_with_scene = true;
    effects.push_back(its);
    return its;
}
HeldEffect* SharedEffects::make_cover(const StringId&, bool) { return nullptr; }
HeldEffect* SharedEffects::hurt_cover() { return nullptr; }
HeldEffect* SharedEffects::struck_cover() { return nullptr; }
HeldEffect* SharedEffects::loss_cover(bool) { return nullptr; }
void SharedEffects::let_fly(HeldEffect*) {}
void SharedEffects::give_back(HeldEffect*) {}
void SharedEffects::begin(HeldEffect*) {}
void tint(HeldEffect*, const float (&)[4]) {}
SharedEffects& shared_effects() {
    static SharedEffects all;
    return all;
}
void end_shared_effects() {}
}  // namespace msr::game

int main() {
    crt::set_game_float_mode();
    g_game = new GameObject;
    listen_to_sounds();
    static const AbilityKind kPulse{StringId("ScanningPulse"), StringId("ITEM_SPECIAL_ENERGY_SCANNING_PULSE")};
    static Space space{StringId("level")};
    g_level_blocks = new Blocks(space);
    static SubAreas areas;
    SubArea area;
    SubAreaState now;
    now.m_area = &area;
    ScenarioEntities level(game_entities());
    Pulse* pulse = nullptr;
    PictureGroup* pictures = nullptr;
    int32_t number = -1;
    std::vector<std::unique_ptr<CPickableItemComponent>> items;
    const auto bits = [](float value) { return std::bit_cast<uint32_t>(value); };
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; words >> value; return value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        const auto text = [&words] { std::string its; words >> its; return its == "-" ? "" : its; };
        const auto block_at = [](uint32_t at) { return &g_level_blocks->m_groups[at / 100]->m_blocks[at % 100]; };
        int near = -1;
        if (what == "new") {                         // the one before stays, as nothing here takes it apart
            shared_effects().m_followers.clear(), effects.clear();
            g_level_blocks->m_named.clear(), g_level_blocks->m_groups.clear();
            items.clear(), level.m_hidden_items.clear();
            auto* const part = new CAbilityComponent;
            for (int i = 0; i < 2; ++i) {
                whom[i] = new CEntity;
                if (next()) whom[i]->ways[size_t(Way::kFX)] = new CFXComponent, whom[i]->way(Way::kFX)->entity = whom[i];
            }
            part->entity = whom[0];
            game_entities().m_first_player = EntityHandle(whom[0]), game_entities().m_second_player = EntityHandle(whom[1]);
            has_effects = true;
            pulse = new Pulse(kPulse);
            pulse->begin(*part);
            number = pulse->m_pictures, pictures = picture_pool().group(number);
            for (PooledPicture& each : pictures->m_pictures) std::ranges::fill(each.m_color, 1.0f), std::ranges::fill(each.m_color_now, 1.0f);   // which were drawn by chance
            if (!next()) picture_pool().drop_strips(StringId("scanningpulse"));
            has_effects = next();
            if (!next()) game_entities().m_second_player = {};
            taken.clear(), sounds_asked.clear();
            crt::seed_random(526);
        } else if (what == "group") {                // one more, under that name, or under none
            const std::string name = text();
            auto made = std::make_unique<BlockGroup>(uint32_t(g_level_blocks->m_groups.size() + 1), 40);
            for (uint32_t left = next(); left; --left) {
                Block its;
                its.m_state = BlockState(next()), its.m_kind = BlockKind(next()), its.m_at.x = real(), its.m_at.y = real();
                made->m_blocks.push_back(its);
            }
            if (!name.empty()) {
                auto& named = g_level_blocks->m_named;
                const StringId id(name.c_str());
                auto at = std::ranges::find(named, id, [](const auto& each) { return each.first; });
                if (at == named.end()) at = named.insert(at, {id, {}});
                at->second.push_back(made.get());
            }
            g_level_blocks->m_groups.push_back(std::move(made));
        } else if (what == "state") {
            Block& its = *block_at(next());
            its.m_state = BlockState(next());
        } else if (what == "items") {                // those that hide, each behind a block or none
            game_entities().m_scenario = next() ? &level : nullptr;
            items.clear(), level.m_hidden_items.clear();
            for (uint32_t left = next(); left; --left) {
                const uint32_t at = next();
                items.push_back(std::make_unique<CPickableItemComponent>());
                items.back()->m_block = at == 0xFFFF ? nullptr : block_at(at);
                level.m_hidden_items.push_back(items.back().get());
            }
        } else if (what == "area") {
            g_sub_areas = next() ? &areas : nullptr;
            area_now(areas) = next() ? &now : nullptr;
            area.m_setups.clear();
            if (next()) area.m_setups.append(SubAreaSetup()), area.m_setups.begin()->m_name = StringId("Default");
            if (const std::string its = text(); area.m_setups.size()) area.m_setups.begin()->m_blocks = StringId(its.c_str());
            area.m_blocks = StringId(text().c_str());
            now.m_blocks = StringId(text().c_str());
        } else if (what == "around") {
            auto& numbers = CTunableAbilityScanningPulse::s_tunable;
            numbers.discovered_tiles_distance = real();
            pulse->m_her_place = {real(), real()};
            pulse->m_shows_for = real();
            Vector3 at{real(), real(), real()};
            whom[0]->place.put_at(at);
            ScreenFade& fade = g_game->m_first_fade;
            fade.m_fade_in_waits = next(), fade.m_rectangle->m_is_fading = next(), fade.m_is_out = next();
            cutscene_plays(g_cutscenes, next());
            if (!next()) pulse->m_sound = 0;
            pulse->m_pictures = next() ? number : -1;
            spins[0] = next(), spins[1] = next();
            pulse->state(next());
            numbers.discovered_tile_initial_color = {real(), real(), real()}, numbers.discovered_tile_initial_alpha = real();
            numbers.discovered_tile_color = {real(), real(), real()}, numbers.discovered_tile_alpha = real();
            numbers.discovered_tile_end_color = {real(), real(), real()}, numbers.discovered_tile_end_alpha = real();
        } else if (what == "has") {                  // blocks that are shown already
            pulse->m_blocks.clear();
            for (uint32_t left = next(); left; --left) {
                const uint32_t at = next();
                pulse->m_blocks.push_back(at == 0xFFFF ? nullptr : block_at(at));
            }
        } else if (what == "turned") {
            BlockGroup& its = *g_level_blocks->m_groups[next()];
            pulse->blocks_have_turned(its, next());
        } else if (what == "show") {
            show_blocks(*pulse);
        } else if (what == "left") {
            pulse->left();
        } else if (what == "near") {
            Block its;
            its.m_at.x = real(), its.m_at.y = real();
            near = is_near(*pulse, its);
        } else if (what == "arguments") {
            FunctionCall given;
            if (next()) {
                const float lasts = real(), last = real();
                const std::string place = text(), hers = text();
                given.arguments.write(&lasts, sizeof lasts), given.arguments.write(place.c_str(), place.size() + 1), given.arguments.write(hers.c_str(), hers.size() + 1);
                given.arguments.write(&last, sizeof last), given.arguments.move_to(0);
            }
            near = pulse->take_arguments(given);
        } else if (what == "on") {                   // one of its effects is seen or not
            const uint32_t which = next();
            if (const uint32_t on = next(); which < effects.size()) effects[which]->set_on(on);
        } else if (what == "plays") {
            pulse->begins_to_play();
        } else if (what == "stops") {
            pulse->stops_playing(whom[next()]);
        } else if (what == "lay") {
            const uint32_t which = next();
            lay_on(*pulse, which < effects.size() ? effects[which] : nullptr, whom[next()]);
        }
        const CAbilityScanningPulse& p = *pulse;
        std::printf("shows %x lasts %x size %x sound %d answer %d\nblocks", bits(p.m_shows_for), bits(p.m_lasts), bits(p.m_charge_size), p.m_sound != 0, near);
        for (const Block* const each : p.m_blocks) {
            int its = -1;
            for (size_t group = 0; group < g_level_blocks->m_groups.size(); ++group)
                if (const auto& all = g_level_blocks->m_groups[group]->m_blocks; !all.empty() && each >= all.data() && each < all.data() + all.size()) its = int(group * 100 + size_t(each - all.data()));
            std::printf(" %d", its);
        }
        std::printf("\npictures %d %d\n", pictures->m_on, pictures->m_held->m_object.m_on);
        for (const PooledPicture& each : pictures->m_pictures) {
            std::printf("%d%d%d %d %x", each.m_shown, each.m_place_is_own, each.m_hides_after_fade, each.m_strip != nullptr, bits(each.m_strip_time));
            for (const float value : {each.m_place.x, each.m_place.y, each.m_place.z, each.m_fade_left}) std::printf(" %x", bits(value));
            for (const auto* const four : {&each.m_color_now, &each.m_fade_from, &each.m_fade_to})
                for (const float value : *four) std::printf(" %x", bits(value));
            std::puts("");
        }
        for (const HeldEffect* const each : effects) std::printf("effect %d %d\n", each->m_object.m_on, each->m_object.m_with_scene);
        for (const CEntity* const each : whom)
            if (const auto* const its = static_cast<const CFXComponent*>(each->way(Way::kFX))) say_followers(*its);
        std::fputs(taken.c_str(), stdout), taken.clear();
        say_sounds();
        std::printf("next %x\n.\n", uint32_t(crt::random()));
        std::fflush(stdout);
    }
    std::_Exit(0);   // what is made up here isn't owned as in play
}
