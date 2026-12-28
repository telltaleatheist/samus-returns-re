// The game itself, without a window, with the three tsumuri of the hot room of Area 1. Each walks along its wall, round its corners, to one end, turns, walks to the other and turns again. The shell of one keeps
// a beam off, but not a missile, nor a beam from below; hurt without room for a trail, it turns round, but not twice within a second and a half. With room it leaves one, which hurts
// Samus again and again, and goes from its beginning on after three seconds. Samus hangs among them, and the hits are made up. With MSR_PICTURES, a folder, pictures
// are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/scene.h"
#include "game/graphics/world_drawer.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/balance_file.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/tsumuri_ai.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kFrames = 1300;
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

struct Nothing : gfx::Renderer {
    void draw(const gfx::DrawSettings&, const gfx::Draw&) override {}
} nothing;

const char* const pictures = std::getenv("MSR_PICTURES");

struct Told {
    std::optional<gfx::ScreenClear> clear;           // or a draw
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({{}, settings, draw}); }
    void clear(const gfx::ScreenClear& what) override { told.push_back({what, {}, {}}); }
} keeper;

// The level, less the menus.
void save(const std::string& name) {
    if (!pictures) return;
    keeper.told.clear();
    gfx::Renderer* const before = std::exchange(g_renderer, &keeper);
    ScenePass& world = *g_frame_drawing->m_scene->m_passes[kPassWorld];
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    world.draw();
    g_renderer = before;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(gfx::SettingsRenderer::kAcross, gfx::SettingsRenderer::kTopLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0, 0, 0, 1}, 1});
        for (Told one : keeper.told) {
            if (one.clear) {
                renderer.clear(*one.clear);
                continue;
            }
            one.settings.changed = ~0u;
            renderer.draw(one.settings, one.draw);
        }
    }
    gfx::Image out;
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
}

constexpr Vector3 kAmong{-8300, 2800, 0};            // in the air
Vector3 stand = kAmong;

CEntity& who() { return *game_entities().m_player.get(); }

enum class Leg { kWalk, kHit, kTrail, kDone } leg = Leg::kWalk;

struct One {                                     // of the three
    CEntity* it = nullptr;
    Vector3 least{1e9f, 1e9f, 0}, most{-1e9f, -1e9f, 0};
    bool turned = false;
    int turns = 0;
    bool along = true;                               // it leans as its line does

    void look() {
        const Vector3 at = it->place.place(), angles = it->place.angles();
        least = {std::min(least.x, at.x), std::min(least.y, at.y), 0}, most = {std::max(most.x, at.x), std::max(most.y, at.y), 0};
        const bool turns_now = action_has(*it, "Turn");
        if (turns_now && !turned) ++turns;
        turned = turns_now;
        const auto* const walks = dynamic_cast<const CEnemyMovement*>(it->way(Way::kMovement));
        const float up = msr::turned(turn_by(angles), {0, 1, 0}).x * walks->walk.m_normal.x + msr::turned(turn_by(angles), {0, 1, 0}).y * walks->walk.m_normal.y;
        if (!walks->walk.m_on_curve && !turns_now && up < 0.99f) along = false;
    }
};
std::vector<One> all;

void find() {
    all.clear();
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (CEntity* const one = each.get(); one && one->actor_class && one->actor_class->name == StringId("tsumuri")) all.push_back({one});
}

HitResult hit(CEntity& it, uint32_t kinds, float side) {   // on its shell; 1: from over it, -1: from below
    Hit one{};
    one.m_by = &who(), one.m_kinds = kinds, one.m_damage = 1;
    auto* const parts = dynamic_cast<CCollisionComponent*>(it.way(Way::kCollision));
    one.m_touched = parts ? parts->find(StringId("protection")) : nullptr;
    check(one.m_touched, "it has a shell");
    const Vector3 up = msr::turned(turn_by(it.place.angles()), {0, 1, 0});
    one.m_contact.m_normal = {up.x * side, up.y * side, up.z * side}, one.m_contact.m_says = Contact::kNormal;
    return life_of(it)->hit(one);
}

void walk(uint32_t frame) {
    if (frame < kPut + 60) return find();
    if (all.size() != 3) return check(false, "there are three tsumuri"), leg = Leg::kDone, void();
    for (One& each : all) each.look();
    if (frame % 20 == 0 && frame < 460) save("walks_" + std::to_string(frame));
    if (frame < 900 && std::any_of(all.begin(), all.end(), [](const One& each) { return each.turns < 2 || each.turned; })) return;
    for (const One& each : all) {
        std::printf("  %u: from %.0f, %.0f to %.0f, %.0f, turned %d times\n", frame, double(each.least.x), double(each.least.y), double(each.most.x), double(each.most.y), each.turns);
        check(each.turns >= 2 && each.most.x - each.least.x + each.most.y - each.least.y > 380, "it walks up and down its wall, turning at either end");
        check(each.along, "with its foot to the wall");
    }
    leg = Leg::kHit;
}

void shoot(uint32_t frame) {
    static const uint32_t began = frame;
    static int turns = 0;
    const uint32_t since = frame - began;
    One& one = all[1];
    one.look();
    if (since == 30) {
        const float life = life_of(*one.it)->life();
        check(hit(*one.it, kPowerBeam, 1) == HitResult::kNoHarm && life_of(*one.it)->life() == life, "its shell keeps a beam off");
        turns = one.turns;
        check(hit(*one.it, kMissile, 1) == HitResult::kHurt && life_of(*one.it)->life() < life, "a missile hurts it");
    }
    if (since == 45) check(one.turns == turns + 1, "and it turns round");
    if (since == 55) check(hit(*one.it, kPowerBeam, -1) == HitResult::kHurt, "from below a beam hurts it, too"), turns = one.turns;
    if (since == 70) check(one.turns == turns, "but it doesn't turn again so soon"), leg = Leg::kTrail;
}

CTsumuriAIComponent& ai_of(CEntity& it) { return dynamic_cast<CTsumuriAIComponent&>(*it.way(Way::kAI)); }

float length_of(const Polygon& line) {
    float all = 0;
    for (uint32_t i = 1; i < line.m_corners.size(); ++i) all += std::hypot(line.m_corners.begin()[i].at.x - line.m_corners.begin()[i - 1].at.x, line.m_corners.begin()[i].at.y - line.m_corners.begin()[i - 1].at.y);
    return all;
}

// `lost`: of her life, in the step before.
void leave(uint32_t frame, float lost) {
    static uint32_t hit_at = 0, over_at = 0, hurt_at = 0;
    static EntityHandle trail;
    static std::vector<std::pair<uint32_t, float>> hurts;
    static float whole = 0;
    static const StringId kAlarm("actors/samus/damage_alarm.wav"), kGas("actors/tsumuri/tsumuri_gas_loop.wav");
    static bool alarm = false, hums = false;
    CEntity& it = *all[1].it;
    CTsumuriAIComponent& ai = ai_of(it);
    const auto line_of = [&]() -> const CTrailCollision* { return trail ? dynamic_cast<const CTrailCollision*>(trail->way(Way::kCollision)) : nullptr; };
    if (!hit_at) {
        if (!ai.m_drool.has_room() || ai.m_has_trail || !plays_action(it, "walk")) return;
        life_of(it)->set_life(life_of(it)->most(), false);
        hit(it, kMissile, 1);
        hit_at = frame;
    } else if (frame == hit_at + 3) {
        check(plays_action(it, "scared") && ai.m_has_trail && !ai.m_drool.m_trail, "hurt where there is room, it is about to leave a trail");
    } else if (!over_at) {
        trail = ai.m_drool.m_trail;
        if (!trail || !plays_action(it, "walk")) return;
        whole = length_of(line_of()->m_line), over_at = frame;
        std::printf("  the trail is %.0f long, at %.0f, %.0f\n", double(whole), double(trail->place.place().x), double(trail->place.place().y));
        check(whole > 330 && whole < 480, "it runs as far as the trail may get, and walks on");
        save("trail");
        const Vector3 from = trail->place.place();
        const Vector2 corner = line_of()->m_line.m_corners.begin()[line_of()->m_line.m_corners.size() / 2].at;
        stand = {from.x + corner.x, from.y + corner.y - 60, 0};
        hurt_at = frame;
    } else if (frame < hurt_at + 75) {
        if (lost > 0) hurts.push_back({frame, lost});
        alarm |= sounds_heard_of(kAlarm) > 0, hums |= sounds_heard_of(kGas) > 0;
        if (frame == hurt_at + 74) stand = kAmong;
        if (frame == hurt_at + 5) save("trail_hurts");
    } else if (line_of() && line_of()->m_age < 3) {
        if (length_of(line_of()->m_line) != whole) check(false, "for three seconds it stays");
    } else if (line_of()) {
        static float before = whole;
        const float now = length_of(line_of()->m_line);
        if (now > before) check(false, "then it gets shorter");
        before = now;
    } else {
        for (const auto& [at, much] : hurts) std::printf("  hurt at %u by %.2f\n", at - hurt_at, double(much));
        check(hurts.size() >= 2 && hurts[0].second == hurts[1].second && std::abs(int(hurts[1].first - hurts[0].first) - 16) < 2, "on it Samus is hurt, and again half a second later");
        std::printf("  gone %u steps after\n", frame - over_at);
        check(hums, "the trail is heard"), check(alarm, "and an alarm while it hurts her"), check(!sounds_heard_of(kAlarm), "but not when she is off it");
        check(!ai.m_has_trail, "at last it is gone, and the tsumuri may leave another");
        leg = Leg::kDone;
    }
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s010_area1"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    if (frame < kPut || !game_entities().m_player.get() || leg == Leg::kDone) return;
    if (frame == kPut) {
        g_renderer = &nothing;
        static_cast<CInventoryComponent*>(who().way(Way::kInventory))->set(StringId("ITEM_VARIA_SUIT"), 1);   // or the heat of the room hurts her in place of the trail
    }
    const float lost = life_of(who())->most() - life_of(who())->life();
    life_of(who())->set_life(life_of(who())->most(), false);
    leg == Leg::kWalk ? walk(frame) : leg == Leg::kHit ? shoot(frame) : leave(frame, lost);
    who().put_at({stand.x, stand.y, who().place.place().z});
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main() {
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-tsumuri-in-play-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        run_game(kFrames, input, *files, nullptr, &looks);
    }
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != 23 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 23 && !wrong ? 0 : 1;
}
