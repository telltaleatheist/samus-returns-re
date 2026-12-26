// The tutorials' parts on the requests of tests/world/tutorials.py, which has the original's side. stdin: a command to a line; stdout: the message asked for, each part, what is kept and which
// entities are to go, and a line with a dot.
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/space.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/blocks.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/sub_areas.h"
#include "game/world/tutorial_component.h"
#include "game/world/tutorial_message.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr auto kUnasked = TutorialMessage(99);
constexpr const char* kKinds[] = {"missile", "aiming", "both"};
constexpr const char* kTriggers[] = {"TG_Tutorial_Missile", "TG_Tutorial_Aiming", "TG_Tutorial_Shoot"};
constexpr const char* kKept[] = {"entity_tutorial_missile_done", "entity_tutorial_aiming_done", "entity_tutorial_missile_aiming_done"};
bool hangs;

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Level {
    explicit Level(uint32_t triggers) {
        g_level_blocks = &blocks;
        samus.ways[size_t(Way::kAim)] = &aim;
        game_entities().m_first_player = EntityPointer(&samus);
        parts[0] = std::make_unique<CTutorialMissileComponent>();
        parts[1] = std::make_unique<CTutorialAimingComponent>();
        parts[2] = std::make_unique<CTutorialMissileAimingComponent>();
        for (int i = 0; i < 3; ++i) {
            parts[i]->entity = &entities[i], parts[i]->settings = &settings;
            triggers_there[i] = triggers >> i & 1;
            if (triggers_there[i]) game_entities().m_stepped.add(StringId(kTriggers[i]), &its_triggers[i]);
        }
    }
    ~Level() {
        for (auto& each : parts) each.reset();
        g_level_blocks = nullptr;
        game_entities().m_going.clear();
        for (int i = 0; i < 3; ++i)
            if (triggers_there[i]) game_entities().m_stepped.remove(StringId(kTriggers[i]));
        game_entities().m_first_player = {};
        samus.ways[size_t(Way::kAim)] = nullptr;
    }

    Space space{StringId("level")};
    Blocks blocks{space};
    CEntity samus, entities[3], its_triggers[3];
    CAimComponent aim;
    CCharClassComponent settings;
    bool triggers_there[3];
    std::array<std::unique_ptr<CTutorialComponent>, 3> parts;
};

void set_kept(uint32_t values) {
    Blackboard& board = g_game->m_board;
    NamedValues& kept = board.section(section_of_level()).values;
    kept.~NamedValues(), new (&kept) NamedValues;
    board.lock(false);
    for (int i = 0; i < 3; ++i)
        if (values >> 2 * i & 1) board.set(section_of_level(), StringId(kKept[i]), bool(values >> (2 * i + 1) & 1));
}

void obey(Level& level, const std::string& what, const std::string& kind, std::istream& given) {
    static bool locked;
    const auto next = [&given] { uint32_t value = 0; return given >> std::hex >> value, value; };
    CTutorialComponent* part = nullptr;
    int which = 0;
    for (; which < 3; ++which)
        if (kind == kKinds[which]) { part = level.parts[which].get(); break; }
    if (what == "new") set_kept(0), hangs = locked = false;
    else if (what == "around") {
        hangs = next(), level.aim.m_holds = next(), level.aim.m_free_angle = std::bit_cast<float>(next()), locked = next();
        g_game->m_board.lock(locked);
    } else if (what == "kept") set_kept(next()), g_game->m_board.lock(locked);
    else if (what == "breaks") {
        if (level.blocks.m_listener) level.blocks.m_listener->block_broke();   // as Blocks::set_state does; tutorials_in_play breaks blocks
    } else if (what == "step") part->step(std::bit_cast<float>(next()));
    else if (what == "goes") level.parts[which].reset();
    else if (what == "renew") part->renew();
    else if (what == "begin") part->begin_play();
    else if (what == "in") part->on_enter();
    else if (what == "out") part->on_exit();
    else if (what == "reset") part->player_is_reset(g_game->m_board);
}

void show(const Level& level) {
    std::printf("message %d\n", int(g_tutorial_message));
    for (int i = 0; i < 3; ++i) {
        const auto* const part = static_cast<const CTutorialOfBlocks*>(level.parts[i].get());
        if (!part) continue;
        std::printf("%s %d %d %d hears %d", kKinds[i], part->m_is_inside, part->m_done, part->m_done_at, level.blocks.m_listener == part);
        if (const auto* const its = dynamic_cast<const CTutorialMissileComponent*>(part)) std::printf(" %d", its->m_listened);
        if (const auto* const its = dynamic_cast<const CTutorialMissileAimingComponent*>(part)) std::printf(" %x %x '%s'", bits(its->m_shows_after), bits(its->m_hung_for), its->m_charge_effect.c_str());
        std::printf(" '%s' '%s'\n", part->m_was_done.c_str(), part->m_trigger.c_str());
    }
    std::printf("kept");
    for (const char* const each : kKept) {
        bool value = false;
        std::printf(" %s", !g_game->m_board.get(section_of_level(), StringId(each), &value) ? "-" : value ? "1" : "0");
    }
    std::printf("\ngoing");
    for (int i = 0; i < 3; ++i) std::printf(" %d%s", level.entities[i].is_going, !level.triggers_there[i] ? "-" : level.its_triggers[i].is_going ? "1" : "0");
    std::puts("\n.");
    std::fflush(stdout);
}

}  // namespace

// In place of the game's, which would need an animation.
namespace msr::game {
const ActionCall::Span* action_tag(const CEntity&, const char*) { return nullptr; }
bool action_has(const CEntity&, const char* tag) { return hangs && std::string(tag) == "Hang"; }
bool plays_action(const CEntity&, const char*) { return false; }
bool start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool has_action(const CEntity&, const char*) { return false; }
void start_action_at_end(const CEntity&, const char*) {}
bool names_action(NamedValues&, StringId*) { return false; }
}  // namespace msr::game

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    std::unique_ptr<Level> level;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, kind;
        words >> what >> kind;
        if (what == "new") {
            uint32_t triggers = 0;
            words >> std::hex >> triggers;
            level.reset();
            level = std::make_unique<Level>(triggers);
        }
        g_tutorial_message = kUnasked;
        obey(*level, what, kind, words);
        show(*level);
    }
}
