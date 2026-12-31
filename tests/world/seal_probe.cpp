// The part of a seal, on the requests of tests/world/seal.py, which has the original's side. stdin: a request to a line, its words with tabs between; stdout: what it does and keeps, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/camera/camera_around.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/resource/model_file.h"
#include "game/world/action_by_name.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/dna_seal.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/hazardous_pool.h"
#include "game/world/husks.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/smart_object.h"
#include "panels_noted.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

const StringId kGame("GAME"), kPlayer("PLAYER"), kNoSection(""), kUsed("entity_LE_Seal_usedDNA"), kFound("|LE_Seal"), kExplained("DNAMechIntroDone"), kFinished("entity_P_finished"), kDna("ITEM_ADN");
constexpr const char* kHusks[] = {"H0", "H1", "H2"};
constexpr const char* kPools[] = {"LE_B", "LE_HazarousPool"};
const CEntity* g_samus;
bool g_busy;

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Platform : CWeightActivatedPlatformSmartObjectComponent {
    void usable_was_found() override { std::puts("the platform is told"); }
};
struct Life : CLifeComponent {
    void set_life(float, bool) override { std::puts("she is filled up"); }
    HitResult hit(Hit&) override { return {}; }
};
struct Effect : EffectInPass {
    void set_on(bool on) override { m_on = on; }
};
struct Seal : CMetroidDNAUsableComponent {
    using CMetroidDNAUsableComponent::player_comes;
    void show() const {
        std::printf("state %u %d %d %d %x %x wants %d found %d", state(), m_is_explained, m_takes, m_has_all, bits(m_until_next), bits(m_since), m_wants, m_was_found);
        for (const String* const each : {&m_pool, &m_other_pool, &m_own_camera}) std::printf(" '%s'", each->c_str());
    }
};

// The names of the parts of its model for one DNA.
std::vector<std::string> parts_of_model() {
    std::vector<std::string> all;
    for (const char* const what : {"dna", "cristal", "empty"})
        for (int i = 1; i <= 10; ++i) all.push_back(what + std::string(i == 10 && *what != 'c' ? "" : "0") + std::to_string(i));
    return all;
}

struct Level {
    SoundsNoted sounds;
    explicit Level(const std::vector<std::string>& given) {
        seal.name = StringId("LE_Seal"), samus.name = StringId("Samus"), platform.name = StringId("P");
        for (int i = 0; i < 2; ++i) pools[i].name = StringId(kPools[i]);
        for (CEntity* const each : {&seal, &samus, &platform, &pools[0], &pools[1]}) each->on = true, each->waits_for_group = false;
        for (CEntity* const each : {&seal, &pools[0], &pools[1]}) game_entities().m_stepped.add(each->name, each);
        static const StringId kPool("HAZAROUSPOOL");
        pool_its.name = kPool, smart_its.name = StringId("SMARTOBJECT"), usable_its.name = StringId("USABLE");
        for (int i = 0; i < 2; ++i) acid[i].entity = &pools[i], acid[i].settings = &pool_its, pools[i].parts.append(&acid[i]);
        smart.entity = &platform, smart.settings = &smart_its, platform.parts.append(&smart);

        auto* const object = new ModelObject;
        for (const std::string& each : parts_of_model()) object->m_ids.push_back({StringId(each.c_str()), false});
        static std::vector<std::string> names;
        if (names.empty()) {
            names.push_back("MP_FXMeshMtl00_00");
            for (int i = 1; i <= 10; ++i) names.push_back("MP_DNABubbleMtl00_04" + std::to_string(i));
        }
        materials.resize(names.size());
        object->m_materials.reserve(names.size());
        for (size_t i = 0; i < names.size(); ++i) {
            materials[i].name = names[i].c_str();
            Material& each = object->m_materials.emplace_back();
            each.m_from = &materials[i];
            for (int which = 0; which < 3; ++which) each.m_mix[which] = materials[i].colors.mix[which];
        }
        const float eyes[] = {1, 1, 0, 1};
        std::copy(eyes, eyes + 4, materials[0].colors.mix[0]);
        held.m_object.m_item->m_drawn = object, held.m_object.m_shown = true;
        model.entity = &seal, model.m_held = &held;

        for (const char* const each : {"blink", "receive"}) {
            HeldEffect* const one = effects_held.emplace_back(std::make_unique<HeldEffect>(std::make_unique<Effect>(), HeldEffect::kOfParticles)).get();
            one->m_object.m_on = false;
            effects.m_kept.push_back({.m_effect = one, .m_name = StringId(each)});
        }
        effects.entity = &seal;
        g_husks.clear(), g_husk_in_use = nullptr, g_husk_is_shown = g_husk_is_chosen = false;
        for (int i = 0; i < 3; ++i) {
            Husk& husk = g_husks.emplace_back();
            husk.map.set(i == 1 ? "s010_area1" : ""), husk.name.set(kHusks[i]);
            husks[i].name = StringId(kHusks[i]), husks[i].on = true, husks[i].waits_for_group = false;
            game_entities().m_stepped.add(husks[i].name, &husks[i]);
            husk_lights.push_back(std::make_unique<HeldEffect>(std::make_unique<Effect>(), HeldEffect::kOfParticles));
            husk_lights.back()->m_object.m_on = false;
            husk_effects[i].m_kept.push_back({.m_effect = husk_lights.back().get(), .m_name = StringId("husk")});
            husk_effects[i].entity = &husks[i], husks[i].ways[size_t(Way::kFX)] = &husk_effects[i];
        }
        for (auto [entity, animation] : {std::pair{&samus, &animations[0]}, std::pair{&seal, &animations[1]}}) {
            entity->ways[size_t(Way::kAnimation)] = animation;
            animation->entity = entity, animation->m_default = StringId("relax");
        }
        seal.ways[size_t(Way::kAudio)] = &sounds;
        seal.ways[size_t(Way::kModelUpdater)] = &model, seal.ways[size_t(Way::kFX)] = &effects;
        life.m_life = 1, life.m_most = 99;
        samus.ways[size_t(Way::kInventory)] = &items, samus.ways[size_t(Way::kLife)] = &life;

        usable_its.m_prepare_left = StringId("a6c"), usable_its.m_prepare_right = StringId("a70"), usable_its.m_use_begins = StringId("a74"), usable_its.m_usable_begins = StringId("a78"), usable_its.m_use = StringId("a7c");
        usable_its.m_usable = StringId("a80"), usable_its.m_use_leaves = StringId("a84"), usable_its.m_usable_leaves = StringId("a88"), usable_its.m_use_ends = StringId("a8c"), usable_its.m_usable_ends = StringId("a90");
        usable_its.m_use_idle = StringId("a94"), usable_its.m_use_seconds = 0, usable_its.m_ends_with_all = StringId("aa0"), usable_its.m_waits_after = StringId("ac0");
        usable_its.m_all_camera = StringId("aa4"), usable_its.m_all_camera_id = StringId("aa8"), usable_its.m_end_camera = StringId("aac"), usable_its.m_end_camera_id = StringId("ab0"), usable_its.m_checking_camera = StringId("ab8"), usable_its.m_checking_camera_id = StringId("abc");
        part.take_settings(&usable_its, false), part.entity = &seal, seal.parts.append(&part);
        MemoryStream values;
        if (const int32_t wants = int32_t(std::stoul(given[1], nullptr, 16)); wants >= 0) {
            values.write(&wants, 4);
            for (size_t i = 2; i < given.size(); ++i) values.write(given[i].c_str() + 1, uint32_t(given[i].size()));
        }
        part.set_scenario_params(values);
        g_samus = &samus, game_entities().m_first_player = EntityHandle(&samus);
    }
    ~Level() {
        effects.m_kept.clear();
        for (int i = 0; i < 3; ++i) husk_effects[i].m_kept.clear(), game_entities().m_stepped.forget(husks[i]), husks[i].ways.fill(nullptr);
        for (CEntity* const each : {&seal, &samus, &platform, &pools[0], &pools[1]}) game_entities().m_stepped.forget(*each), each->parts.clear(), each->ways.fill(nullptr);
        game_entities().m_player = game_entities().m_first_player = {};
        model.m_held = nullptr;
    }

    void obey(const std::vector<std::string>& given) {
        Blackboard& board = g_game->m_board;
        const std::string& what = given[0];
        const auto number = [&given](size_t i) { return uint32_t(std::stoul(given.at(i), nullptr, 16)); };
        const auto real = [&number](size_t i) { return std::bit_cast<float>(number(i)); };
        if (what == "begin" || what == "reset") {
            if (number(1) < 100) board.set(kNoSection.hash(), kUsed, int32_t(number(1)));
            if (number(2) < 2) board.set(kGame.hash(), kExplained, number(2) == 1);
            if (number(3) < 2) board.set(kNoSection.hash(), kFound, number(3) == 1);
            if (what == "begin") part.pre_begin_play(), part.begin_play();
            else part.player_is_reset(board);
        } else if (what == "around") {
            g_busy = number(1), items.set(kDna, real(2));
            game_entities().m_player = number(3) ? EntityHandle(&samus) : EntityHandle();
            part.m_belongs_to = number(4) ? EntityHandle(&platform) : EntityHandle();
        } else if (what == "step") part.step(real(1));
        else if (what == "use") part.use(&samus);
        else if (what == "approach") approach_seal("LE_Seal", int32_t(number(1)));
        else if (what == "may") std::printf("answer %d\n", part.may_be_used());
        else if (what == "can") std::printf("answer %d\n", part.can_be_used());
        else if (what == "hint") std::printf("answer %d\n", std::get<bool>(part.get_class()->field(StringId("bShouldHintUseDNA"))->get(part)));
        else if (what == "explained") {
            MemoryStream none;
            part.explained(none);
        } else if (what == "renew") part.renew();
        else if (what == "find") part.find();
        else if (what == "comes") part.player_comes();
        else if (what == "shown") husk_was_shown();
        else if (what == "husks") for (size_t i = 0; i < 3; ++i) g_husks[i].m3C = number(i + 1);
        else if (what == "receive") part.player_uses_it();
        if (String key(""); board.get(kPlayer.hash(), StringId("CheckPointKey"), &key)) {
            String start("[MANTAIN]");
            board.get(kPlayer.hash(), StringId("StartPoint"), &start);
            std::printf("keeps %s %s\n", key.c_str(), start.c_str());
            board.remove(kPlayer.hash());
        }
    }

    void show() const {
        say_sounds();
        say_panels();
        part.show();
        std::printf(" default %s\nmodel ", animations[1].m_default.c_str());
        const DrawnModel& drawn = *held.m_object.m_item;
        const ModelObject& object = *held.m_object.m_item->model();
        for (const ObjectMeshId& each : object.m_ids) std::printf("%d", each.m_shown);
        std::printf(" ");
        for (size_t i = 1; i <= 10; ++i) std::printf("%d", object.m_materials[i].m_mix[1][3] != 0);
        std::puts("");
        std::vector<std::string> changes;
        for (uint32_t i = 0; i < drawn.m_change_count; ++i) {
            const MixChange& each = drawn.m_changes[i];
            char line[200];
            std::snprintf(line, sizeof line, "changes %s %u %x %x %x %x %x", materials[each.m_material].name, each.m_which, bits(each.m_to[0]), bits(each.m_to[1]), bits(each.m_to[2]), bits(each.m_to[3]), bits(each.m_seconds));
            changes.push_back(line);
        }
        std::ranges::sort(changes);
        for (const std::string& each : changes) std::puts(each.c_str());
        std::printf("effects");
        for (const auto& each : effects_held) std::printf(" %d%d", each->m_object.m_on, static_cast<const EffectInPass&>(each->m_object).m_off_at_end);
        std::printf(" dna %x drains ", bits(items.amount(kDna)));
        const auto list = [this](bool CHazarousPoolComponent::* which) {
            std::string all;
            for (int i = 0; i < 2; ++i)
                if (acid[i].*which) all += (all.empty() ? "" : " ") + std::string(kPools[i]);
            return all;
        };
        Blackboard& board = g_game->m_board;
        bool on = false;
        std::printf("%s fills %s finished %d\n", list(&CHazarousPoolComponent::m_drains).c_str(), list(&CHazarousPoolComponent::m_fills).c_str(), board.get(kNoSection.hash(), kFinished, &on) && on);
        std::printf("husks ");
        for (const auto& each : husk_lights) std::printf("%d", each->m_object.m_on);
        CIngameMenu& menu = panels();
        std::printf(" in use '%s' %d%d says %d flash ends %d\n", g_husk_in_use ? g_husk_in_use->name.c_str() : "", g_husk_is_shown, g_husk_is_chosen, menu.m_enough_is_husk ? menu.m_enough_step : 0, menu.m_minimap.m_flash_ends);
        menu.m_enough_step = 0, menu.m_minimap.m_flash_ends = false, menu.m_minimap.m_flash_is_seal = true;
        std::printf("kept");
        const auto say_int = [&board](const StringId& section, const StringId& name) {
            int32_t value = 0;
            std::printf(" %s", board.get(section.hash(), name, &value) ? ("i" + std::to_string(uint32_t(value))).c_str() : "-");
        };
        const auto say_flag = [&board](const StringId& section, const StringId& name) {
            bool value = false;
            std::printf(" %s", board.get(section.hash(), name, &value) ? value ? "b1" : "b0" : "-");
        };
        say_int(kNoSection, kUsed), say_flag(kNoSection, kFound), say_flag(kGame, kExplained);
        for (const char* const name : {"CurrentDNAMechID", "CurrentDNAMechScenario"})
            if (String text(""); board.get(kGame.hash(), StringId(name), &text)) std::printf(" s'%s'", text.c_str());
            else std::printf(" -");
        say_int(kGame, StringId("CurrentDNAMechMax"));
        if (String text(""); board.get(kGame.hash(), StringId("CurrentHusk"), &text)) std::printf(" s'%s'", text.c_str());
        else std::printf(" -");
        std::puts("");
    }

    CEntity seal, samus, platform, pools[2], husks[3];
    CFXComponent husk_effects[3];
    std::vector<std::unique_ptr<HeldEffect>> husk_lights;
    CAnimationComponent animations[2];
    CModelUpdaterComponent model;
    HeldModel& held = *new HeldModel;
    std::vector<resource::ModelMaterial> materials;
    std::vector<std::unique_ptr<HeldEffect>> effects_held;
    CFXComponent effects;
    CCharClassComponent pool_its, smart_its;
    CCharClassMetroidDNAUsableComponent usable_its;
    CHazarousPoolComponent acid[2];
    Platform smart;
    Life life;
    CInventoryComponent items;
    Seal part;
};

}  // namespace

// In place of the game's, which would need an animation tree, a model with joints, and a camera.
namespace msr::game {
void play_camera_around(CEntity* around, const CameraAround& what) {
    if (around == g_samus) std::printf("camera '%s' '%s' %x %d %d\n", what.file.c_str(), what.camera.c_str(), bits(what.exit_seconds), what.other_side, what.loops);
}
const ActionCall::Span* action_tag(const CEntity&, const char*) { return nullptr; }
bool action_has(const CEntity&, const char*) { return false; }
bool plays_action(const CEntity&, const char*) { return g_busy; }
bool action_goes_on(const CEntity&, const StringId&) { return g_busy; }
bool action_is_not_over(const CEntity&, const StringId&) { return g_busy; }
bool start_action(const CEntity& entity, const char* name, uint32_t flags, int32_t) { return std::printf("play %s '%s' %u\n", &entity == g_samus ? "samus" : "seal", name, flags), true; }
bool has_action(const CEntity&, const char*) { return true; }
bool action_may_have(const CEntity&, const char*, const char*) { return false; }
void start_action_at_end(const CEntity&, const char*) {}
bool names_action(NamedValues&, StringId*) { return false; }
bool place_of_joint(const CEntity&, const StringId& name, Vector3*) { return std::printf("flash at %s\n", name.c_str()), true; }
const StringId* second_joint(const CEntity&) { return nullptr; }   // of the same file, so that it isn't linked
}  // namespace msr::game

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    for (Blackboard* const board : {&g_game->m_board, &g_game->m_checkpoint_board}) new (board) Blackboard;
    g_game->m_scenario = StringId("");
    lua::g_state = lua::new_state();
    std::unique_ptr<Level> level;
    for (std::string line; std::getline(std::cin, line);) {
        std::vector<std::string> given;
        std::istringstream words(line);
        for (std::string word; std::getline(words, word, '\t');) given.push_back(word);
        if (given[0] == "new") level.reset(), g_game->m_board.clear(), level = std::make_unique<Level>(given), begin_panels(), panels().m_minimap.m_flash_is_seal = true;
        else level->obey(given), level->show();
        std::puts(".");
        std::fflush(stdout);
    }
}
