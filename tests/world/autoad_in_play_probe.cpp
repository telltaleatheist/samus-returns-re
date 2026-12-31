// The game itself, without a window, with an autoad of Area 4 near the save station: it walks round a block over the shaft. When it sees Samus it gets angry, runs along its path toward her and strikes the ground; the wave
// takes Aeion of her, and for a time she can use no ability, which is seen on her and on the ball. Out of its sight it loses her. A missile makes it angry too, and a strong one kills it: those hits are made up. With MSR_PICTURES, a folder, pictures are saved
// there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this. With "black" it is a black one of Area 7, below the area's pools, which are kept as drained. Its shield keeps missiles
// off until the Beam Burst has heated it through.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/graphics/particle_system.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/ability_component.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/autoad_ai.h"
#include "game/world/enemy_movement.h"
#include "game/world/enemy_shield_component.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/scenario.h"
#include "game/world/special_energy_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kSteps = 1500;
constexpr int kAcross = gfx::SettingsRenderer::kAcross, kLength = gfx::SettingsRenderer::kTopLength;
const char* const pictures = std::getenv("MSR_PICTURES");
int right = 0, wrong = 0;
std::string wrong_ones;

void check(bool good, const std::string& what) {
    std::printf("%s: %s\n", good ? "ok" : "WRONG", what.c_str());
    ++(good ? right : wrong);
    if (!good) wrong_ones += "WRONG: " + what + "\n";
}

struct Told {
    gfx::DrawSettings settings;
    gfx::Draw draw;
};
struct Keeper : gfx::Renderer {
    std::vector<Told> told;
    void draw(const gfx::DrawSettings& settings, const gfx::Draw& draw) override { told.push_back({settings, draw}); }
} keeper;

// The level alone.
void save(const std::string& name) {
    if (!pictures) return;
    keeper.told.clear();
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    g_frame_drawing->m_scene->m_passes[kPassWorld]->draw();
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens");
    static const gfx::GraphicsCard::Picture picture = card->make_picture(kAcross, kLength);
    {
        gfx::SettingsRenderer renderer(card.get());
        renderer.draw_in(picture);
        renderer.clear({false, true, true, {0.2f, 0.25f, 0.35f, 1}, 1});
        for (Told one : keeper.told) {
            one.settings.changed = ~0u;
            renderer.draw(one.settings, one.draw);
        }
    }
    gfx::Image out;
    if (!card->read(picture, &out) || !out.upright().save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
}

std::vector<CSpawnGroupComponent*> groups() {
    static const StringId kGroup("SPAWNGROUP");
    std::vector<CSpawnGroupComponent*> all;
    if (const Scenario* const level = static_cast<const Scenario*>(game_entities().m_scenario))
        for (const EntityHandle& each : level->m_actors)
            if (CEntity* const one = each.get())
                if (auto* const its = dynamic_cast<CSpawnGroupComponent*>(one->part(kGroup))) all.push_back(its);
    return all;
}

std::string actions_of(const CEntity& of) {
    std::string all;
    if (const auto* const its = dynamic_cast<const CAnimationComponent*>(of.way(Way::kAnimation)); its && its->m_tree)
        for (const CAnimatedNode* const node : its->m_tree->m_animated)
            if (node->m_runs && node->m_playing.m28) all += (all.empty() ? "" : " ") + std::string(node->m_playing.m28->name.c_str());
    return all;
}

CSpawnPointComponent* point_of(const char* name) {
    for (const CSpawnGroupComponent* const group : groups())
        for (CSpawnPointComponent* const each : group->m_points)
            if (each->entity->name == StringId(name)) return each;
    return nullptr;
}
CEntity* made_by(const char* point) {
    const CSpawnPointComponent* const its = point_of(point);
    return its ? its->m_last.get() : nullptr;
}
struct Autoad {
    CEntity* own = nullptr;
    CAutoadAIComponent* ai = nullptr;
    CLifeComponent* life = nullptr;
    CSideEnemyMovement* moves = nullptr;
    explicit operator bool() const { return ai && life && moves; }
    Vector3 at() const { return own->place.place(); }
};
Autoad autoad_of(const char* point) {
    CEntity* const one = made_by(point);
    if (!one) return {};
    return {one, dynamic_cast<CAutoadAIComponent*>(one->way(Way::kAI)), life_of(*one), dynamic_cast<CSideEnemyMovement*>(one->way(Way::kMovement))};
}

// Its path goes round a block over the shaft. She stands on a ledge below it, where it doesn't look; on one beside it; or behind the rock there, where it can't see her.
struct Kind {
    const char *level, *start, *point, *shockwave, *aeion, *disables;
    Vector2 below, beside, behind;
    float walked_to;                                 // so far along, she hasn't been seen
    int way;                                         // there: left -1, right 1
    uint32_t least, most;                            // steps until it has lost her
    const char* lost;
    int checks;
    bool has_shield;
};
constexpr Kind kPlain{"s040_area4", "ST_SaveStation", "Autoad_004", "fDamageAutoadShockwave", "fDamageSEAutoadShockwave", "fDamageAutoadDisableTime", {5600, -1500}, {4600, -1450}, {4050, -1900}, 5200, -1, 140, 200, "five seconds later it has lost her and walks again", 16, false};
// On the black one's ledge, ahead of it; in the hollow under its left end; and on the ledge below its right end.
constexpr Kind kBlack{"s070_area7", "ST_ChozoUnlockAreaDNA_Checkpoint_001", "AutoadBlack_001", "fDamageAutoadBlackShockwave", "fDamageSEAutoadBlackShockwave", "fDamageAutoadBlackDisableTime", {-15067, -4650}, {-14000, -4040}, {-13632, -4340}, -14600, 1, 30, 200, "from where it can't get to her it lets her go, and walks again", 17, true};
const Kind* its_kind = &kPlain;
void stands_at(CEntity& samus, const Vector2& at) { samus.put_at(ground_under(samus, {at.x, at.y, samus.place.place().z})); }

enum class Leg { kWalks, kStrikes, kLoses, kIsHit, kDone } leg = Leg::kWalks;
uint32_t began = kPut + 60;
void next(uint32_t frame) { leg = Leg(int(leg) + 1), began = frame + 1; }
void gives_up(const char* what) { check(false, what), leg = Leg::kDone; }

struct Seen {                                        // of a leg: its actions one after the other, without the side that each is of
    std::string all, now;
    uint32_t since = 0;
    float fastest = 0;                               // on a step
    void step(uint32_t frame, const Autoad& it, const char* name) {
        std::string plays = actions_of(*it.own);
        for (const std::string side : {"right", "left"})
            if (plays.starts_with(side)) plays = plays.substr(side.size());
        if (plays == "walk" || plays == "run") fastest = std::max(fastest, std::hypot(it.moves->real_speed.x, it.moves->real_speed.y) / 30);
        if (plays != now) all += (all.empty() ? "" : " ") + plays, now = plays, since = frame;
        if (frame == since + 6 || frame == since + 30) save(std::string(name) + "_" + std::to_string(frame) + "_" + plays);
    }
};
float walks_at = 0;                                  // on a step, at most

// She is behind it.
void walks(uint32_t frame, CEntity& samus, const Autoad& it) {
    static Seen seen;
    if (frame == began) return stands_at(samus, its_kind->below);
    if (it) seen.step(frame, it, "walks");
    if (frame > began + 400) return gives_up("it walks along its path");
    if (!it || (it.at().x - its_kind->walked_to) * float(its_kind->way) <= 0) return;
    walks_at = seen.fastest;
    std::printf("  %u: %s, at most %.1f on a step\n", frame, seen.all.c_str(), double(walks_at));
    check(it && !it.ai->m_detected && walks_at > 1 && seen.all.find("run") == std::string::npos, "it walks along its path while it doesn't look to her");
    next(frame);
}

// What is seen on whoever plays of a blow that took Aeion and her abilities.
struct Shows {
    bool glows = false;                              // over the model
    bool sparkles = false;                           // the burst to one side
    bool weak = false;                               // what stays on her
    bool shell = false;                              // over the ball, a part of its model
    explicit Shows(CEntity& whom) {
        auto* const effects = dynamic_cast<CFXComponent*>(whom.way(Way::kFX));
        const auto flies = [&](const char* name) {
            const HeldEffect* const its = effects ? effects->effect(StringId(name)) : nullptr;
            return its && its->m_object.m_on && its->m_object.particles() && its->m_object.particles()->m_alive;
        };
        glows = effects && effects->m_loss_model;
        sparkles = flies("sedisolvepartl") || flies("sedisolvepartr");
        weak = flies("sedebufpart");
        const CEntity* const ball = game_entities().m_second_player.get();
        const auto* const drawn = ball ? dynamic_cast<const CModelUpdaterComponent*>(ball->way(Way::kModelUpdater)) : nullptr;
        ModelObject* const model = drawn && drawn->m_held ? drawn->m_held->m_object.m_item->model() : nullptr;
        const ObjectMeshId* const its = model ? model->find_id(StringId("C01_SPEnergy").hash()) : nullptr;
        shell = its && its->m_shown;
    }
};

// She stands in its sight.
void strikes(uint32_t frame, CEntity& samus, const Autoad& it) {
    static Seen seen;
    static float energy = 0, aeion = 0;
    static uint32_t hurt = 0;
    static bool unhurt = false;
    CSpecialEnergyComponent* const hers = aeion_of_player();
    const CAbilityComponent* const abilities = abilities_of_who_plays();
    if (!it || !hers || !abilities) return gives_up("it sees her");
    if (frame == began) return hers->m_most = hers->m_amount = 1000, energy = life_of(samus)->life(), aeion = hers->m_amount, stands_at(samus, its_kind->beside);
    seen.step(frame, it, "strikes");
    static bool sparkled = false;
    const Shows shows(samus);
    if (hurt && frame - hurt <= 20 && (frame - hurt) % 4 == 0) save("weakened_" + std::to_string(frame - hurt));
    if (hurt) sparkled = sparkled || shows.sparkles;
    if (!hurt && abilities->m_disabled_for <= 0) unhurt = !shows.glows && !shows.sparkles && !shows.weak && !shows.shell;
    if (!hurt && abilities->m_disabled_for > 0) {
        hurt = frame;
        check(!abilities->m_can_be_used, "she can use no ability from then on");
        check(std::abs(abilities->m_disabled_for - attack_damage(its_kind->disables)) < 0.05f, "for as long as the game's numbers say");
    }
    if (frame > began + 400) return gives_up("it strikes the ground, and the wave reaches her");
    if (!hurt || frame < hurt + 20) return;
    std::printf("  %u: %s; it runs %.1f on a step; she loses %.0f energy and %.0f Aeion\n", frame, seen.all.c_str(), double(seen.fastest), double(energy - life_of(samus)->life()), double(aeion - hers->m_amount));
    check(seen.all.find("angry relax run") != std::string::npos && seen.all.find("attackshockwave") != std::string::npos, "it gets angry, runs after her and strikes the ground");
    check(it.ai->m_detected && seen.fastest > 1.5f * walks_at, "it runs faster than it walks");
    check(aeion - hers->m_amount == attack_damage(its_kind->aeion), "the wave takes Aeion of her, once");
    check(energy - life_of(samus)->life() == attack_damage(its_kind->shockwave), "and as much energy as the game's numbers say: none");
    check(unhurt && shows.glows && sparkled && shows.weak && shows.shell, "a glow runs over her, sparks fly off, and it is seen on her that she has no abilities");
    next(frame);
}

void press_down(CEntity& whom, bool last) {
    static bool held = false;
    InputListener& to = dynamic_cast<CInputComponent*>(whom.way(Way::kInput))->m_listener;
    for (const uint64_t key : {kInputStickY, kInputStickYFull}) {
        if (!held) to.take({key, InputEvent::kPressed, 0.0f, -1});
        to.take({key, InputEvent::kHeld, 0.0f, -1});
        if (last) to.take({key, InputEvent::kReleased, 0.0f, 0.0f});
    }
    held = !last;
}

// She goes where it can't see her, and becomes the ball there.
void loses(uint32_t frame, CEntity& samus, const Autoad& it) {
    static Seen seen;
    static uint32_t lost = 0;
    CAbilityComponent* const abilities = abilities_of_who_plays();
    if (!it || !abilities) return gives_up("it loses her");
    if (frame == began) return script::call("Game.SetItemAmount", {"Samus", "ITEM_MORPH_BALL", its_kind->has_shield ? 0.0f : 1.0f}), stands_at(samus, its_kind->behind);
    seen.step(frame, it, "loses");
    if (!lost && !it.ai->m_detected) lost = frame;
    const Shows shows(samus);
    const bool is_ball = &samus == game_entities().m_second_player.get();
    if (lost && !its_kind->has_shield) {                 // a second blow, made up; then she becomes the ball
        const uint32_t since = frame - lost;
        if (since == 1) abilities->disable_for(2.5f);
        for (const uint32_t at : {5u, 35u})
            if (since >= at && since < at + 4) press_down(samus, since == at + 3);
        if (since == 36) check(!is_ball && shows.glows, "the glow stays on her, though it has run through");
        if (since == 50) {
            save("weak_ball");
            check(is_ball && shows.weak && shows.shell && !shows.glows, "as she becomes the ball it is seen on that, but for the glow");
            CEntity* const first = game_entities().m_first_player.get();
            check(first && !Shows(*first).weak && !Shows(*first).glows, "and no more on her");
        }
    }
    if (frame > began + 400) return gives_up("it loses her, and she has her abilities again");
    if (!lost || frame < lost + 30 || !abilities->m_can_be_used) return;
    std::printf("  %u: %s; lost after %u steps\n", frame, seen.all.c_str(), lost - began);
    check(lost - began > its_kind->least && lost - began < its_kind->most && it.moves->side_walk == StringId("walk"), its_kind->lost);
    check(abilities->m_disabled_for <= 0, "she can use her abilities again");
    check(is_ball != its_kind->has_shield && !shows.weak && !shows.shell, "and nothing of it is seen any more");
    next(frame);
}

// The black one's shield keeps missiles off, though it goes after her for one; shots that heat it, as the Beam Burst's do, get through, and it has hardly any life of its own.
void is_shielded(uint32_t frame, CEntity& samus, const Autoad& it) {
    static Seen seen;
    static bool noticed = false, closed = true, through = false;
    CEnemyShieldComponent* const shield = it ? shield_of(*it.own) : nullptr;
    const auto hits = [&](uint32_t kinds, float heat) {
        Hit one{};
        one.m_by = &samus, one.m_kinds = kinds, one.m_damage = 100, one.m6C = heat > 0 ? 1.0f : 0, one.m70 = heat;
        return it.life->hit(one);
    };
    if (it) seen.step(frame, it, "is_shielded");
    if (frame == began) {
        if (!shield) return gives_up("the black one has a shield");
        const float whole = it.life->life();
        check(dynamic_cast<CAutoadBlackAIComponent*>(it.ai), "it is a black one, with a shield");
        check(hits(kMissile, 0) == HitResult::kNoHarm && it.life->life() == whole && shield->m_heat == 0, "a missile does nothing to it, and the shield stays cold");
    }
    noticed = noticed || (it && it.ai->m_detected);
    if (frame == began + 5) check(noticed, "but it goes after her for that");
    if (shield && !through && frame >= began + 60 && frame % 5 == 0) {
        if (hits(kWeaponBoost, 0.34f) == HitResult::kNoHarm) closed = closed && it.life->life() > 0;
        else through = true, check(closed && shield->m_is_through && frame > began + 65, "hot through, the shield lets a shot in");
    }
    if (it && frame < began + 250) return;
    std::printf("  %u: %s\n", frame, seen.all.c_str());
    check(!it && seen.now.starts_with("death"), "which kills it");
    next(frame);
}

// Two missiles, made up: the first makes it angry though it doesn't see her.
void is_hit(uint32_t frame, CEntity& samus, const Autoad& it) {
    static Seen seen;
    static bool noticed = false;
    const auto hits = [&](float damage) {
        Hit one{};
        one.m_by = &samus, one.m_kinds = kMissile, one.m_damage = damage;
        return it.life->hit(one);
    };
    if (it) seen.step(frame, it, "is_hit");
    if (frame == began && it) hits(1);
    if (it && it.ai->m_detected && !noticed) noticed = true, check(frame < began + 5, "it goes after her once it is hit, though it doesn't see her");
    if (frame == began + 60 && it) hits(1e6f);
    if (it && frame < began + 200) return;
    std::printf("  %u: %s\n", frame, seen.all.c_str());
    check(!it && seen.now.starts_with("death"), "a strong one kills it");
    next(frame);
}

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        for (const char* const pool : {"entity_LE_HazarousPool_001_enabled", "entity_LE_HazarousPool_002_enabled"})
            if (its_kind == &kBlack) game.m_board.set(StringId(its_kind->level).hash(), StringId(pool), false);
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String(its_kind->level), String(its_kind->start), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kAsk + 40 ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    if (static bool given = false; !given) {         // the heat there would kill her
        given = true;
        script::call("Game.SetItemAmount", {"Samus", "ITEM_VARIA_SUIT", 1.0f});
        life_of(*samus)->set_most(899), life_of(*samus)->set_life(899, true);
    }
    if (frame < kPut) return;
    if (frame == kPut) g_renderer = &keeper;
    const Autoad it = autoad_of(its_kind->point);
    if (its_kind == &kBlack)                         // the others there would come between
        for (CEntity* const each : game_entities().m_stepped.m_entities)
            if (each && (std::string_view(each->name.c_str()).starts_with("pool#gullugg") || std::string_view(each->name.c_str()).starts_with("pool#glowfly"))) each->on = false;
    if (frame < kPut + 60) return keeper.told.clear();
    if (frame == began) life_of(*samus)->set_life(899, true);
    if (leg == Leg::kWalks) walks(frame, *samus, it);
    else if (leg == Leg::kStrikes) strikes(frame, *samus, it);
    else if (leg == Leg::kLoses) loses(frame, *samus, it);
    else if (leg == Leg::kIsHit) (its_kind->has_shield ? is_shielded : is_hit)(frame, *samus, it);
    keeper.told.clear();
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main(int count, char** arguments) {
    if (count > 1 && std::string(arguments[1]) == "black") its_kind = &kBlack;
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-autoad-in-play-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        run_game(kSteps, input, *files, nullptr, &looks);
    }
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != its_kind->checks || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == its_kind->checks && !wrong ? 0 : 1;
}
