// The game itself, without a window, in the first level with the player, and an effect of the level's own files, which this fires. Then those that the game fires: a hard hit's, those of a missile and of the block that it breaks and that comes back, what is seen where shots hit, and a hundred bombs'. It is looked at in what the
// renderer is told: that it comes after all that is solid, among see-through things and a shot's pictures by the numbers in its file, and only then by how far away it is, that it is drawn too where rock hides it, and isn't where the
// camera doesn't look. With MSR_PICTURES, a folder, pictures are saved there, and compared where rock hides it, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder
// made for this.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "game/combat/shots.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/cover_in_pass.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_billboards.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/particle_system.h"
#include "game/graphics/scene_steps.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/shared_effects.h"
#include "game/graphics/world_entries.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/resource/resource_manager.h"
#include "game/tunables/balance_file.h"
#include "game/world/action_tags.h"
#include "game/world/blocks.h"
#include "game/world/bomb_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/player_life.h"
#include "game/world/projectile_movement.h"
#include "game/world/spawn_point.h"
#include "game/world/scenario.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"
#include "platform/system/close_request.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kStarts = kPut + 60, kLooks = kStarts + 20, kFires = kLooks + 21, kHidden = kFires + 40, kBack = kHidden + 60, kEnds = kBack + 40, kHit = kEnds + 30, kMissile = kHit + 100, kShot = kMissile + 1000, kActions = kShot + 560, kBall = kActions + 400, kBombs = kBall + 60, kLast = kBombs + 2500;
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

// The level alone. Then g_world_entries has its see-through things in the order in which they were drawn.
void draw_level() {
    keeper.told.clear();
    reset_drawing(*g_frame_drawing->m_drawer);
    g_frame_drawing->m_drawer->tell_frame();
    g_frame_drawing->m_scene->m_passes[kPassWorld]->draw();
}

// What `keeper` was told.
gfx::Image save_told(const std::string& name) {
    gfx::Image out;
    static gfx::GraphicsCard::Failure failure;
    static const auto card = gfx::GraphicsCard::open(&failure, true);
    if (!card) return check(false, "the graphics card opens"), out;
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
    if (!card->read(picture, &out) || !(out = out.upright()).save_png(std::string(pictures) + "/" + name + ".png")) check(false, "a picture is saved");
    return out;
}

constexpr const char* kDoor = "actors/props/door/fx/doorchargecharge_heatopenfx.bcptl";
HeldEffect *held = nullptr, *other = nullptr;

void end_soon(HeldEffect& its) { static_cast<EffectInPass&>(its.m_object).m_left = 0; }

bool is_of(const HeldEffect* its, const ObjectNode* node) {
    return its && std::ranges::any_of(its->m_object.particles()->m_nodes, [node](const ObjectNode& each) { return &each == node; });
}

void save(const std::string& name) {
    if (pictures) draw_level(), save_told(name);
}

// What was drawn: m a model's, e the effect's, o the other's, p small pictures.
std::string order() {
    std::string all;
    for (uint32_t i = 0; i < g_world_entries.m_order_count; ++i) {
        const WorldEntry& one = *g_world_entries.m_order[i];
        all += one.m_kind == 8 ? 'p' : is_of(held, one.m_node) ? 'e' : is_of(other, one.m_node) ? 'o' : 'm';
    }
    return all;
}

HeldEffect* fire(const char* name, const Vector3& at) { return shared_effects().fire(StringId(name), at, {0, 0, 0}, 1.0f, {1, 1, 1}); }

// Where the effect is in what the renderer is told, by telling it once without.
struct Place {
    size_t before = 0, its = 0;                // draws before it, and its own
    std::vector<gfx::DrawSettings> settings;
    std::vector<Told> without;                       // what is drawn when it isn't
};
Place place_of(PassObject& object) {
    const auto same = [](const Told& a, const Told& b) { return a.draw.indices == b.draw.indices && a.draw.count == b.draw.count && a.settings.program == b.settings.program; };
    uint16_t& part = object.item()->m_part;
    const uint16_t had = std::exchange(part, uint16_t(0));
    draw_level();
    std::vector<Told> without = keeper.told;
    part = had;
    draw_level();
    Place its;
    its.its = keeper.told.size() - without.size();
    while (its.before < without.size() && same(without[its.before], keeper.told[its.before])) ++its.before;
    for (size_t i = its.before; i < its.before + its.its; ++i) its.settings.push_back(keeper.told[i].settings);
    its.without = std::move(without);
    return its;
}

size_t different_points(const gfx::Image& a, const gfx::Image& b) {
    size_t all = 0;
    for (size_t i = 0; i + 4 <= std::min(a.rgba.size(), b.rgba.size()); i += 4) all += !std::equal(&a.rgba[i], &a.rgba[i] + 3, &b.rgba[i]);
    return all;
}

size_t alive(const ParticleSystem& effect) {
    size_t all = 0;
    for (const ParticleSet& set : effect.m_sets) all += set.m_alive;
    return all;
}

// How many points of the picture are the effect's; and how many would be if nothing hid it.
std::pair<size_t, size_t> points_of(PassObject& object, const std::string& name) {
    const Place its = place_of(object);
    const gfx::Image with = save_told(name);
    for (size_t i = its.before; i < its.before + its.its; ++i) keeper.told[i].settings.depth.test = false;
    const gfx::Image over_all = save_told(name + "_over_all");
    keeper.told = its.without;                       // not by its draws, as another effect's may be just like them
    const gfx::Image without = save_told(name + "_without");
    return {different_points(with, without), different_points(over_all, without)};
}

PassObject* const* things(uint32_t* count) { return g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer->m_objects->all(count); }

bool is_in_pass(const PassObject* its) {
    uint32_t count = 0;
    PassObject* const* const all = things(&count);
    return std::find(all, all + count, its) != all + count;
}

bool is_file(const HeldEffect& its, const char* name) { return its.m_file->name() == StringId(name).hash(); }

HeldEffect* flying(const char* name) {
    for (HeldEffect* const each : shared_effects().m_fired)
        if (is_file(*each, name)) return each;
    return nullptr;
}

constexpr const char *kDust = "actors/characters/samus/fx/groundlanding.bcptl", *kRunDust = "actors/characters/samus/fx/groundlandingrun.bcptl";

// Those that fly, but for the dust at her feet as she lands or turns.
std::vector<HeldEffect*> but_dust() {
    std::vector<HeldEffect*> all = shared_effects().m_fired;
    std::erase_if(all, [](const HeldEffect* each) { return is_file(*each, kDust) || is_file(*each, kRunDust); });
    return all;
}

Block* block_at(const Vector2& at) {
    for (const auto& group : g_level_blocks->m_groups)
        for (Block& each : group->m_blocks)
            if (each.m_at.x == at.x && each.m_at.y == at.y) return &each;
    return nullptr;
}

CEntity* flying_missile() {
    for (CEntity* const each : game_entities().m_stepped.m_entities)
        if (dynamic_cast<CMissileMovement*>(each->way(Way::kMovement))) return each;
    return nullptr;
}

// She fires a missile at a wall, with its flame and its ignition behind it, turns around, and fires one at a block that only missiles break, and which stays away. Then she shoots a block that comes back.
void breaks_blocks(uint32_t since, CEntity& samus) {
    static constexpr const char *kExplosion = "maps/blocks/breakable_block_undefined/fx/explosion.bcptl", *kRespawn = "maps/blocks/breakable_block_undefined/fx/respawn.bcptl";
    constexpr uint32_t kReadies = 60, kWall = kReadies + 10, kTurns = kWall + 60, kFires = kTurns + 30, kGoes = kFires + 80, kShoots = kGoes + 60, kEnds = kShot - kMissile - 100;
    static Vector3 was_at;
    static HeldEffect *hit = nullptr, *breaks = nullptr;
    static uint32_t met = 0, broke = 0, shot = 0, back = 0, along = 0, flames = 0;
    static float most_off = 0, flame_off = 0, flame_was = 9, least_x = 1e9f, most_x = -1e9f;
    std::vector<HeldEffect*> fired = but_dust();
    std::erase_if(fired, [](const HeldEffect* each) { return std::abs(each->m_object.m_place.place().x + 1450) < 5; });   // RockIcicle_012's, which falls beside her again and again
    Block *const first = block_at({700, 2400}), *const second = block_at({-1800, 2000});
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    if (since == 0) was_at = samus.place.place(), samus.put_at({300, 2400, was_at.z}), check(first && first->m_kind == BlockKind::kMissile && second && second->m_kind == BlockKind::kPowerBeam, "there is a block for missiles, and one for shots");
    if (!first || !second || !input) return;
    const auto place = [](HeldEffect& its) { return its.m_object.m_place.place(); };
    const auto is_drawn = [](HeldEffect* its, const char* name) {
        check(its && place_of(its->m_object).its > 0, std::string(name) + " is drawn");
        if (pictures && its) check(points_of(its->m_object, name).first > 100, "and in the picture");
    };
    const auto is_colored = [&](const Block& block) {
        const float (&color)[4] = breaks->m_object.particles()->m_mix[0];
        std::printf("at step %u, its color %.2f %.2f %.2f\n", since, double(color[0]), double(color[1]), double(color[2]));
        check(place(*breaks).x == block.m_at.x + 50 && place(*breaks).y == block.m_at.y + 50, "in the middle of the block");
    };
    if (since >= kReadies && since < kFires + 10) input->m_listener.take({kInputR, since == kReadies ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
    for (const uint32_t fires : {kWall, kFires, kShoots})
        if (since >= fires && since < fires + 3) input->m_listener.take({kInputY, static_cast<InputEvent>(since - fires + 1), 0.0f, 1.0f});
    if (since >= 40 && since < 45) input->m_listener.take({kInputStickX, InputEvent::kHeld, 0.0f, -1.0f});   // to the wall
    if (since >= kTurns && since < kTurns + 5) input->m_listener.take({kInputStickX, InputEvent::kHeld, 0.0f, 1.0f});
    if (since < kTurns && !met && !fired.empty()) met = since, hit = fired[0], std::printf("a missile meets the wall at %.0f %.0f\n", double(place(*hit).x), double(place(*hit).y));
    if (met && since == met + 4) check(fired.size() == 1 && fired[0] == hit && hit->m_object.m_bounds.m_radius == 200, "a missile that meets a wall fires its effect"), is_drawn(hit, "missile_wall");
    CEntity* const missile = since < kTurns && !met ? flying_missile() : nullptr;
    HeldEffect* const ignition = missile ? dynamic_cast<CFXComponent*>(missile->way(Way::kFX))->effect(StringId("ignition")) : nullptr;
    if (HeldEffect* const flame = ignition && !ignition->m_object.m_on ? dynamic_cast<CFXComponent*>(missile->way(Way::kFX))->effect(StringId("burstmodel")) : nullptr) flame_was = flame->m_object.m_place.scale().x;
    if (Matrix joint; ignition && ignition->m_object.m_on && dynamic_cast<CModelUpdaterComponent*>(missile->way(Way::kModelUpdater))->m_held->m_object.m_item->joint_place(StringId("DC_Root"), joint)) {
        const Vector3 there = place(*ignition), from = placed(joint, {0, 0, -11});
        most_off = std::max({most_off, std::abs(there.x - from.x), std::abs(there.y - from.y), std::abs(there.z - from.z)});
        least_x = std::min(least_x, there.x), most_x = std::max(most_x, there.x);
        if (++along == 3) check(ignition->m_object.m_seen && place_of(ignition->m_object).its > 0, "a missile's ignition is seen, and drawn");
        if (along == 3 && pictures) check(points_of(ignition->m_object, "ignition").first > 20, "and in the picture");
        HeldEffect* const flame = dynamic_cast<CFXComponent*>(missile->way(Way::kFX))->effect(StringId("burstmodel"));
        if (along == 3) {
            check(flame && flame->m_object.is_model() && flame->m_object.m_on && place_of(flame->m_object).its > 0, "a flame, which is a model, is drawn behind it too");
            if (pictures && flame) check(points_of(flame->m_object, "flame").first > 20, "and is in the picture");
            check(flame && flame->m_object.m_place.scale().x > 1.09f && flame_was < 0.51f, "larger than before its drive started");
        }
        if (flame) ++flames, flame_off = std::max({flame_off, std::abs(place(*flame).x - from.x), std::abs(place(*flame).y - from.y)});
    }
    if (since == kTurns) {
        std::printf("a missile's ignition is on for %u steps, from x %.1f to %.1f, %.3f off its joint at most\n", along, double(least_x), double(most_x), double(most_off));
        check(along > 3 && most_off < 1 && most_x - least_x > 50, "it goes along with the missile");
        std::printf("the flame is %.3f off its joint at most\n", double(flame_off));
        check(flames > 3 && flame_off < 1, "and so does the flame");
    }
    if (since == kTurns) check(met && fired.empty() && first->m_state != BlockState::kBroken, "it is over, and the block is whole"), samus.put_at({500, 2400, was_at.z});
    if (since > kTurns && !broke && first->m_state == BlockState::kBroken) {
        broke = since, breaks = flying(kExplosion);
        for (HeldEffect* const each : fired) if (each != breaks) hit = each;
        check(fired.size() == 2 && hit && breaks && std::abs(place(*hit).x - 700) < 5, "a missile that hits the block fires its effect there, and the block that breaks another");
        if (breaks) is_colored(*first), check(breaks->m_object.particles()->m_mix[0][1] < 0.2f, "in the red of the blocks for missiles");
    }
    if (broke && since == broke + 4) is_drawn(hit, "missile_block"), is_drawn(breaks, "block_breaks");
    if (since == kGoes) check(broke && fired.empty(), "both are over"), samus.put_at({-2000, 2000, was_at.z});
    if (since > kGoes && !shot && second->m_state == BlockState::kBroken) {
        shot = since, breaks = flying(kExplosion);
        check(breaks && fired.size() == 1, "a block that a shot breaks fires its effect too");
        if (breaks) is_colored(*second), check(breaks->m_object.particles()->m_mix[0][1] > 0.4f, "in the gray of the blocks for the power beam");
    }
    if (shot && !back && second->m_state == BlockState::kStanding) {
        back = since, breaks = flying(kRespawn);
        check(breaks && fired.size() == 1, "it comes back with an effect");
        if (breaks) is_colored(*second);
    }
    if (back && since == back + 6) is_drawn(breaks, "block_back");
    if (since == kEnds) check(back && fired.empty(), "that is over too"), samus.put_at(was_at);
}

// The one nearest to the start, whose AI is off from the beginning, so that it stays.
CEntity* hornoad() {
    CEntity* const point = game_entities().m_scenario ? game_entities().m_scenario->find(StringId("Hornoad_003")) : nullptr;
    const auto* const its = point ? dynamic_cast<const CSpawnPointComponent*>(point->part(StringId("SPAWNPOINT"))) : nullptr;
    return its ? its->m_last.get() : nullptr;
}

// She shoots at the wall, then at a hornoad, and with the Charge Beam at that wall again.
void shows_hits(uint32_t since, CEntity& samus) {
    constexpr uint32_t kWall = 40, kGoes = 90, kCreature = kGoes + 100, kReturns = kCreature + 60, kHolds = kReturns + 40, kLetsGo = kHolds + 90, kEnds = kActions - kShot - 40;
    static Vector3 was_at;
    static uint32_t hit_at = 0, hits = 0, charged_at = 0;
    static const ShotHit* hit = nullptr;
    static HeldEffect* charged = nullptr;
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    if (!input) return check(false, "she hears the buttons");
    const auto fires = [&](uint32_t from, uint32_t steps) {
        if (since >= from && since < from + steps) input->m_listener.take({kInputY, since == from ? InputEvent::kPressed : since + 1 == from + steps ? InputEvent::kReleased : InputEvent::kHeld, 0.0f, 1.0f});
    };
    const auto goes = [&](const Vector3& to, float angle) { samus.put_at(to), samus.place.take_angles({0, angle, 0}); };
    ShotHits& all = g_shots.m_hits;
    PassObject &burst = all.m_shown[0][ShotHits::kPlain]->m_object, &glow = all.m_shown_glows[0][ShotHits::kPlain]->m_object;
    if (since == 0) was_at = samus.place.place(), goes({-250, 2400, was_at.z}, -1.5707964f);
    if (since == kReturns) goes({-250, 2400, was_at.z}, -1.5707964f), static_cast<CInventoryComponent*>(samus.way(Way::kInventory))->set(StringId("ITEM_WEAPON_CHARGE_BEAM"), 1);
    if (since == kGoes) samus.put_at({-750, 2100, was_at.z});
    if (since >= kGoes + 70 && since < kReturns - 10) {   // she aims down at it
        input->m_listener.take({kInputL, since == kGoes + 70 ? InputEvent::kPressed : InputEvent::kHeld, 0.0f, 1.0f});
        for (const uint64_t key : {kInputStickX, kInputStickXFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, 0.97f});
        for (const uint64_t key : {kInputStickY, kInputStickYFull}) input->m_listener.take({key, InputEvent::kHeld, 0.0f, -0.24f});
    }
    fires(kWall, 3), fires(kCreature, 3), fires(kHolds, kLetsGo - kHolds + 1);
    if (!hit && since < kReturns)
        for (const ShotHit& each : all.m_hits)
            if (each.m_seen && each.m_look != ShotHits::kCharged) {
                hit = &each, hit_at = since, ++hits;
                std::printf("a shot hits at %.0f %.0f, after %u steps\n", double(each.m_at.x), double(each.m_at.y), since - (since < kGoes ? kWall : kCreature));
                check(each.m_look == ShotHits::kPlain, hits == 1 ? "a shot that hits a wall is seen there" : "and one that hits a creature");
            }
    if (hit && since == hit_at + 7) {
        const std::string name = hits == 1 ? "shot_wall" : "shot_creature";
        if (hits == 2) if (const CEntity* const it = hornoad()) std::printf("which is at %.0f %.0f\n", double(it->place.place().x), double(it->place.place().y)), check(std::abs(it->place.place().x - hit->m_at.x) < 100 && std::abs(it->place.place().y - hit->m_at.y) < 150, "where that stands");
        const Billboard& picture = all.m_lists[0][ShotHits::kPlain][0];
        check(burst.m_on && glow.m_on && std::abs(picture.m_at.x - hit->m_at.x) <= 10 && std::abs(picture.m_at.y - hit->m_at.y) <= 10, "its burst and its glow are where it hit");
        check(place_of(burst).its == 2 && place_of(glow).its == 2, "both are drawn twice, over what is behind them and as light");
        if (pictures) check(points_of(burst, name).first > 50 && points_of(glow, name + "_glow").first > 50, "and in the picture");
    }
    if (hit && since == hit_at + 20) check(!hit->m_seen && !burst.m_on && !glow.m_on, "after a quarter of a second it is over"), hit = nullptr;
    if (since >= kLetsGo && !charged && (charged = flying("actors/weapons/powerbeam/fx/explosioncharge.bcptl"))) charged_at = since;
    if (charged && since == charged_at + 5) {
        check(charged->m_object.m_place.place().x < -450 && place_of(charged->m_object).its > 0, "a charged shot's hit is an effect at the wall, and it is drawn");
        if (pictures) check(points_of(charged->m_object, "shot_charged").first > 100, "and in the picture");
    }
    if (since == kEnds) check(hits == 2 && charged && shared_effects().m_fired.empty(), "all of them were seen, and are over"), samus.put_at(was_at);
}

ModelInPass& model_of(const CEntity& it) { return dynamic_cast<CModelUpdaterComponent*>(it.way(Way::kModelUpdater))->m_held->m_object; }

void hurt(CEntity& it, float damage) {
    Hit hit;
    hit.m_damage = damage, hit.m_kinds = 1;
    life_of(it)->hit(hit);
}

// Its own flash: no material's own color is left (docs/life.md).
bool is_lit(const CEntity& it) {
    return std::ranges::all_of(model_of(it).m_item->model()->m_materials, [](const Material& each) { return each.m_mix[0][3] == 0; });
}

gfx::Image shown(const std::string& name) {
    draw_level();
    return pictures ? save_told(name) : gfx::Image();
}

// How much of a creature is in the picture: at the same step whole, as it dissolves, and left out.
struct Seen {
    size_t whole, now;
    bool is_told;                                    // it is drawn only where the material was
};
Seen seen(CEntity& it, HeldEffect& in, const std::string& name) {
    float& alpha = in.m_object.cover()->m_item.m_cover.m_color[3];
    uint16_t &its = model_of(it).item()->m_part, &over = in.m_object.item()->m_part;
    draw_level();
    Seen all{0, 0, std::ranges::any_of(keeper.told, [](const Told& one) { return one.settings.depth.test && one.settings.depth.compare == 2 && !one.settings.depth.write; })};
    if (!pictures) return all;
    const gfx::Image now = save_told(name);
    const float was = std::exchange(alpha, 1.0f);
    draw_level();
    const gfx::Image whole = save_told(name + "_whole");
    alpha = was;
    const uint16_t had = std::exchange(its, uint16_t(0)), had_over = std::exchange(over, uint16_t(0));
    draw_level();
    const gfx::Image without = save_told(name + "_without");
    its = had, over = had_over;
    all.whole = different_points(whole, without), all.now = different_points(now, without);
    std::printf("%s: %zu of its %zu points are there\n", name.c_str(), all.now, all.whole);
    return all;
}

// The hornoad that was hit dissolves within 0.25 seconds, and is taken away 0.6 after its action says so, at the frame 19 or, hit from behind, 17, of 30 in a second; so are the steps.
void goes_away(uint32_t since, HeldEffect& in) {
    CEntity* const it = hornoad();
    static uint32_t gone = 0;
    if (since == 0) check(in.m_object.m_on && in.m_object.cover()->m_item.m_cover.m_covered.size() == 1, "and dissolves: the material lies on it");
    if (since == 4 && it) {
        const Seen half = seen(*it, in, "death_half");
        check(half.is_told && in.m_object.m_alpha > 0.3f && in.m_object.m_alpha < 0.7f, "half dissolved it is drawn only where the material was");
        if (pictures) check(half.whole > 300 && half.now * 10 > half.whole && half.now * 10 < half.whole * 9, "and is there in part in the picture");
    }
    if (since == 12 && it) {
        const Seen none = seen(*it, in, "death_gone");
        check(none.is_told && in.m_object.m_alpha <= 0, "after 0.25 seconds it is all dissolved, but still an entity");
        if (pictures) check(none.whole > 300 && none.now * 100 < none.whole, "and is gone from the picture");
    }
    if (!it && !gone) gone = since, std::printf("it is taken away after %u steps\n", gone);
    if (since == 60) check(gone >= 34 && gone <= 38, "it is taken away when its action says so");
}

// What an action sets off: she falls and lands, with dust around her feet, the hornoad charges with an effect that hangs on it, flashes as it is hurt, and it dies, bursts and dissolves.
void acts(uint32_t since, CEntity& samus) {
    static constexpr const char *kDeath = "system/fx/generic/enemydeath.bcptl", *kCharge = "actors/characters/zeta/fx/blockingattackend.bcptl";
    constexpr uint32_t kFalls = 10, kGoes = 100, kCharges = kGoes + 40, kKills = kCharges + 120, kHurts = kKills - 30, kEnds = kBall - kActions - 1;
    static Vector3 was_at;
    static float ground = 0;
    static HeldEffect *dust = nullptr, *burst = nullptr, *charge = nullptr, *dissolves_in = nullptr;
    static gfx::Image unhurt;
    static uint32_t landed = 0, burst_at = 0, charged = 0, along = 0;
    static float most_off = 0, least_x = 1e9f, most_x = -1e9f;
    CEntity* const it = hornoad();
    const auto is_drawn = [](HeldEffect* its, const char* name) {
        check(its->m_object.m_seen && alive(*its->m_object.particles()) > 0 && place_of(its->m_object).its > 0, "it is seen, and drawn");
        if (pictures) check(points_of(its->m_object, name).first > 100, "and in the picture");
    };
    if (since == 0) was_at = samus.place.place(), ground = foot_of(samus).y;
    if (since == kFalls) samus.put_at({was_at.x, was_at.y + 300, was_at.z});
    if (since > kFalls && !landed && (dust = flying(kDust))) {
        landed = since;
        const Vector3 there = dust->m_object.m_place.place(), her = samus.place.place();
        std::printf("she lands after %u steps at %.1f %.1f, her dust is at %.1f %.1f\n", since - kFalls, double(her.x), double(her.y), double(there.x), double(there.y));
        check(std::abs(there.x - her.x) < 60 && std::abs(there.y - ground) < 5, "as she lands there is dust on the ground at her feet");
    }
    if (landed && since == landed + 9) is_drawn(dust, "landing");
    if (since == kGoes) samus.put_at({-750, 2100, was_at.z});
    if (since == kCharges && it) start_action(*it, "attackcharge", 0, 0);
    if (since > kCharges && since < kKills && it) {
        HeldEffect* const its = flying(kCharge);
        if (its && !charge) charge = its, charged = since;
        Matrix joint;
        if (its && dynamic_cast<CModelUpdaterComponent*>(it->way(Way::kModelUpdater))->m_held->m_object.m_item->joint_place(StringId("DC_Ice"), joint)) {
            const Vector3 there = its->m_object.m_place.place(), from = placed(joint, {0, -5, 15});
            most_off = std::max({most_off, std::abs(there.x - from.x), std::abs(there.y - from.y), std::abs(there.z - from.z)});
            least_x = std::min(least_x, there.x), most_x = std::max(most_x, there.x), ++along;
        }
        if (charged && since == charged + 6) is_drawn(charge, "charge");
    }
    if (since == kHurts && it) {
        unhurt = shown("hurt_not");
        hurt(*it, 1);
        const gfx::Image now = shown("hurt");
        check(is_lit(*it), "a hornoad that is hurt and lives on flashes");
        if (pictures) check(different_points(unhurt, now) > 300, "and in the picture");
    }
    if (since == kHurts + 12 && it) check(!is_lit(*it), "for less than a fifth of a second");
    if (since == kKills) {
        std::printf("the charge's effect comes after %u steps, for %u; from x %.1f to %.1f, %.3f off its joint at most\n", charged - kCharges, along, double(least_x), double(most_x), double(most_off));
        check(charged && most_off < 1 && most_x - least_x > 1, "a hornoad that charges has an effect that goes along with its joint");
        check(landed && it, "the hornoad is there");
        if (!it) return;
        const Vector3 at = it->place.place();
        dissolves_in = dynamic_cast<CFXComponent*>(it->way(Way::kFX))->m_dissolving;
        check(dissolves_in && !dissolves_in->m_object.m_on, "it has a material to dissolve in");
        hurt(*it, 1000);
        burst = flying(kDeath), burst_at = burst ? since : 0;
        check(burst && burst->m_object.m_place.place().x == at.x && burst->m_object.m_place.place().y == at.y, "a hornoad that dies bursts where it is");
    }
    if (burst_at && dissolves_in && since <= burst_at + 60) goes_away(since - burst_at, *dissolves_in);
    if (burst_at && since == burst_at + 6) is_drawn(burst, "death");
    if (since == kEnds) check(landed && burst_at && !flying(kDust) && !flying(kDeath) && !flying(kCharge), "both were seen, and are over"), samus.put_at(was_at);
}

// What the game itself fires.
void in_play(uint32_t frame, CEntity& samus) {
    static constexpr const char *kHardHit = "system/fx/hits/hardimpact.bcptl", *kExplosion = "actors/weapons/bomb/fx/explosion.bcptl";
    static const PassObject* of_hit = nullptr;
    static uint32_t before = 0, over = 0, went_off = 0, seen = 0, most = 0;
    static Vector3 where;
    std::vector<HeldEffect*>& fired = shared_effects().m_fired;
    auto* const input = dynamic_cast<CInputComponent*>(samus.way(Way::kInput));
    uint32_t count = 0;
    things(&count);
    if (frame == kHit) {
        for (const int32_t strength : {1, 2}) {
            where = samus.place.place(), where.y += 60;
            Hit hit;
            hit.m_damage = 5, hit.m_whatever = hit.m_always_reacts = true, hit.m_strength = strength;
            hit.m_contact.m_at = where, hit.m_contact.m_says = Contact::kAt;
            dynamic_cast<CPlayerLifeComponent*>(samus.way(Way::kLife))->hit(hit);
            if (strength == 1) check(!flying(kHardHit), "a hit that isn't hard shows none");
        }
        held = flying(kHardHit);
        of_hit = held ? &held->m_object : nullptr;
        check(held && fired.size() == 1 && is_in_pass(of_hit), "a hard hit on Samus fires its effect");
        if (held) check(held->m_object.m_place.place().x == where.x && held->m_object.m_place.place().y == where.y, "where she was hit");
    }
    if (frame == kHit + 4 && held) {
        const Place its = place_of(held->m_object);
        check(held->m_object.m_seen && alive(*held->m_object.particles()) > 0 && its.its > 0, "it is seen, and drawn");
        if (pictures) check(points_of(held->m_object, "hard_hit").first > 100, "the picture has it");
    }
    if (frame > kHit && frame < kMissile && held && !flying(kHardHit)) held = nullptr, over = frame - kHit, check(!is_in_pass(of_hit), "over, it leaves nothing in the pass");
    if (frame >= kMissile && frame < kShot) breaks_blocks(frame - kMissile, samus);
    if (frame >= kShot && frame < kActions) shows_hits(frame - kShot, samus);
    if (frame >= kActions && frame < kBall) acts(frame - kActions, samus);
    if (frame == kBall) {
        std::printf("a hard hit's effect was over after %u steps\n", over);
        check(over > 5, "it was over by itself");
        for (const char* const item : {"ITEM_MORPH_BALL", "ITEM_WEAPON_BOMB"}) script::call("Game.SetItemAmount", {"Samus", item, 1.0f});
    }
    const uint32_t since = frame - kBall;
    if (frame >= kBall && since < 12 && (since < 4 || since >= 8) && input)
        for (const uint64_t key : {kInputStickY, kInputStickYFull}) input->m_listener.take({key, since % 4 ? InputEvent::kHeld : InputEvent::kPressed, 0.0f, -1.0f});
    if (frame < kBombs) return;
    if (frame == kBombs) {
        check(&samus == game_entities().m_second_player.get(), "she is the ball");
        script::call("Game.SetItemAmount", {"morphball", "ITEM_WEAPON_BOMB", 1.0f});
        before = count;
    }
    static std::map<const CBombMovement*, bool> bombs;
    static HeldEffect* aura = nullptr;
    std::map<const CBombMovement*, bool> now;
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (const auto* const its = each.get() ? dynamic_cast<const CBombMovement*>(each.get()->way(Way::kMovement)) : nullptr; its && !each.get()->is_going) {
            now[its] = its->m_went_off;
            if (!aura && !its->m_went_off && its->m_waited > 0.12f) {
                aura = dynamic_cast<CFXComponent*>(each.get()->way(Way::kFX))->effect(StringId("BlueAura"));
                const Vector3 at = each.get()->place.place(), its_place = aura ? aura->m_object.m_place.place() : Vector3{0, 0, 0};
                check(aura && aura->m_object.m_on && aura->m_object.m_seen && place_of(aura->m_object).its > 0, "a bomb that lies there pulses");
                check(its_place.x == at.x && its_place.y == at.y, "where it is");
                if (pictures && aura) check(points_of(aura->m_object, "pulse").first > 50, "and in the picture");
            }
            if (its->m_went_off && !bombs[its] && ++went_off == 1) where = each.get()->place.place(), seen = frame;
        }
    bombs = now;
    most = std::max(most, uint32_t(fired.size()));
    if (went_off < 100 && input && frame % 5 < 3) input->m_listener.take({kInputY, static_cast<InputEvent>(frame % 5 + 1), 0.0f, 1.0f});
    if (seen == frame) {
        held = flying(kExplosion);
        const auto pool = shared_effects().m_pools.find(StringId(kExplosion).hash());
        check(held && pool != shared_effects().m_pools.end() && pool->second->m_effects.size() == 4 && pool->second->m_effects[0] == held, "a bomb that goes off fires the first of the four that were made ahead");
        if (held) check(held->m_object.m_place.place().x == where.x && held->m_object.m_place.place().y == where.y, "where it lay");
    }
    if (seen && frame == seen + 7) check(aura && !aura->m_object.m_on, "it pulses no more after it went off");
    if (seen && held && frame == seen + 7) {
        check(held->m_object.m_seen && alive(*held->m_object.particles()) > 0 && place_of(held->m_object).its > 0, "it is seen, and drawn");
        if (pictures) check(points_of(held->m_object, "bomb").first > 100, "the picture has it");
    }
    static uint32_t last = 0;
    if (went_off >= 100 && !last) last = frame;
    if (last && frame == last + 120) {
        const EffectPool& pool = *shared_effects().m_pools[StringId(kExplosion).hash()];
        std::printf("%u bombs went off in %u steps, up to %u effects at once; %u things in the pass, %u before\n", went_off, last - kBombs, most, count, before);
        check(fired.empty() && count <= before && pool.is_whole() && pool.m_effects.size() == 4, "a hundred bombs leave nothing behind");
        request_close();
    }
    if (frame == kLast) check(false, "a hundred bombs go off");
}

// Samus dissolves in the material that a dying creature does, which nothing in play gives her: here it is laid on her, and all is drawn within one step.
void dissolve(CEntity& samus) {
    DrawnModel* const drawn = dynamic_cast<CModelUpdaterComponent*>(samus.way(Way::kModelUpdater))->drawn_model();
    ModelObject& model = *drawn->model();
    SceneLayer& layer = *g_frame_drawing->m_scene->m_passes[kPassWorld]->m_layer;
    resource::Resource* const file = g_shader_list->resources().load(StringId("system/engine/models/disolve.bcmdl"), resource::Group::Graphics, 0);
    const auto shows = [](const std::string& name) {
        draw_level();
        return pictures ? save_told(name) : gfx::Image();
    };
    const auto where_covered = [] { return std::ranges::count_if(keeper.told, [](const Told& one) { return one.settings.depth.test && one.settings.depth.compare == 2 && !one.settings.depth.write; }); };
    const gfx::Image before = shows("dissolves_not");
    const size_t draws = keeper.told.size();
    const auto equal_before = where_covered();
    CoverInPass cover;
    cover.show_file(file);
    file->manager().give_back(file);
    layer.add(&cover);
    cover.m_item.lay_on(model, false);
    const gfx::Image whole = shows("dissolves_0");
    const size_t more = keeper.told.size() - draws;
    const auto covered = where_covered() - equal_before;
    std::printf("the material is drawn in %zu draws, and %ld of hers go by it\n", more, long(covered));
    const auto without_color = std::ranges::count_if(keeper.told, [](const Told& one) { return !one.settings.depth.color_mask; });
    check(more > 6 && size_t(covered) * 2 == more, "a material lies over Samus: each of her meshes is drawn in it twice more, and then only where it was");
    check(without_color == covered && !keeper.told.front().settings.depth.color_mask, "the first time before all else, and without its color");
    cover.fade_to(0.0f, 1.0f, 1.0f, false, false);
    cover.step(0.5f);
    const gfx::Image half = shows("dissolves_1");
    cover.step(0.5f);
    const gfx::Image gone = shows("dissolves_2");
    check(keeper.told.size() == draws && where_covered() - equal_before == covered, "faded away it isn't drawn any more, but she still only where it is");
    cover.set_on(false);
    const gfx::Image back = shows("dissolves_back");
    check(keeper.told.size() == draws && where_covered() == equal_before, "switched off it lets her be drawn as before");
    layer.remove(&cover);
    if (!pictures) return;
    const size_t all = different_points(before, gone), part = different_points(before, half), little = different_points(before, whole);
    std::printf("of %zu points of hers %zu are gone half way, and %zu at the start\n", all, part, little);
    check(all > 500 && part * 10 > all && part * 10 < all * 9, "in the picture she is there in part half way, and gone at the end");
    check(little * 200 < all, "and whole at the start, where each point of hers is as near as the material's");
    check(different_points(before, back) == 0, "as she is again without it");
}

void at_step(uint32_t frame) {
    static Vector3 at;
    static uint32_t flies = 0;
    static const PassObject* ended = nullptr;
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    if (frame == kPut) g_renderer = &keeper, start_action(*samus, "relax", kOnlyAfter);   // at this start the level's script has her wait as one who uses the ship: so she can't jump, fire or strike
    if (CEntity* const it = hornoad()) it->way(Way::kAI)->is_enabled = false;
    if (frame == kStarts) {
        at = samus->place.place();
        held = fire(kDoor, {at.x + 250, at.y + 150, at.z});
        check(held, "the level's files have the effect");
    }
    if (frame > kEnds + 2) in_play(frame, *samus), keeper.told.clear();
    if (frame > kEnds + 2 || (!held && frame <= kEnds)) return;
    if (other && std::ranges::find(shared_effects().m_fired, other) == shared_effects().m_fired.end()) other = nullptr;   // it was over
    static ParticleSystem none;
    ParticleSystem& effect = held ? *held->m_object.particles() : none;
    if (frame == kLooks) {
        const Place its = place_of(held->m_object);
        std::printf("%zu draws, the effect's %zu after %zu; see-through: %s\n", keeper.told.size(), its.its, its.before, order().c_str());
        check(held->m_object.m_seen && effect.m_seen && alive(effect) > 0, "the camera sees it, and its particles are there");
        check(its.its > 1 && its.before > 0 && its.before + its.its < keeper.told.size() && its.before >= g_world_entries.m_solid_count, "it is drawn after all that is solid, and among what is see-through");
        check(order().find("me") != std::string::npos && order().find("em") != std::string::npos, "between models of the level that are farther away and nearer");
        if (pictures) {
            const auto [points, all] = points_of(held->m_object, "seen");
            std::printf("%zu points of the picture are its, of %zu\n", points, all);
            check(points > 5000 && points * 10 > all * 9, "the picture has it");
        }
        other = fire(kDoor, {at.x + 250, at.y + 150, at.z - 2500});
    }
    if (frame == kLooks + 10 || frame == kLooks + 20) {
        const bool farther = frame == kLooks + 10;
        draw_level();
        const std::string all = order();
        std::printf("with another, %s: %s\n", farther ? "farther away" : "nearer", all.c_str());
        check(all.find('o') != std::string::npos && (farther ? all.rfind('o') < all.find('e') : all.find('o') > all.rfind('e')), farther ? "another farther away is drawn before it" : "and nearer, after it");
        save(farther ? "other_behind" : "other_before");
        if (farther) other->m_object.set_place({at.x + 100, at.y + 50, at.z + 900});
        else end_soon(*other), other = fire("system/fx/hits/lightningarmorhit.bcptl", {at.x - 150, at.y + 100, at.z});
    }
    auto* const input = dynamic_cast<CInputComponent*>(samus->way(Way::kInput));
    if (input && frame >= kFires && frame < kFires + 3) input->m_listener.take({kInputY, static_cast<InputEvent>(frame - kFires + 1), 0.0f, 1.0f});
    if (!flies && frame > kFires && g_shots.m_shots[0].m_flies) flies = frame, held->m_object.set_place({at.x, at.y + 50, at.z + 900});
    if (flies && frame == flies + 3) {
        draw_level();
        const std::string all = order();
        std::printf("with a shot, and another effect: %s\n", all.c_str());
        const size_t shot = all.find('p');
        check(g_shots.m_shots[0].m_flies && shot != std::string::npos && all.rfind('e') < shot, "though nearer than a shot it is drawn before the shot's pictures, as its file says 0, and they have 1");
        check(all.find('o') < all.find('e') && all.rfind('o') > all.rfind('e') && all.rfind('o') < shot, "another effect is farther away: what its materials' groups put last is drawn after the first effect all the same, the rest before it");
        save("shot");
        if (other) end_soon(*std::exchange(other, nullptr));
        held->m_object.set_place({at.x + 60, at.y - 520, at.z - 100});
    }
    if (frame == kHidden) {
        const Place its = place_of(held->m_object);
        check(flies && held->m_object.m_seen && effect.m_seen && alive(effect) > 0 && its.its > 1, "behind her ship's hull it is seen as before, and drawn: only the camera's view counts");
        check(!its.settings.empty() && std::ranges::all_of(its.settings, [](const gfx::DrawSettings& each) { return each.depth.test && !each.depth.write; }), "and each draw is hidden by what is nearer, and hides nothing");
        if (pictures) {
            const auto [points, all] = points_of(held->m_object, "hidden");
            std::printf("%zu points of the picture are its, of %zu\n", points, all);
            check(all > 5000 && points * 4 < all, "the picture has only what rises above the hull");
        }
        samus->put_at({-750, 2100, at.z});
    }
    if (frame == kBack - 1) {
        const Place its = place_of(held->m_object);
        check(!held->m_object.m_seen && !effect.m_seen && its.its == 0 && order().find('e') == std::string::npos, "when the camera looks away it isn't seen, and not drawn");
        check(effect.m_alive && alive(effect) == 0, "nothing of it is born then, but it goes on");
        samus->put_at(at);
        held->m_object.set_place({at.x + 250, at.y + 150, at.z});
    }
    if (frame == kEnds) {
        check(held->m_object.m_seen && effect.m_seen && alive(effect) > 0 && place_of(held->m_object).its > 1, "when it looks there again the effect is back");
        save("back_again");
        end_soon(*held);
        ended = &std::exchange(held, nullptr)->m_object;
    }
    if (frame == kEnds + 2) {
        dissolve(*samus);
        draw_level();
        uint32_t count = 0;
        PassObject* const* const all = things(&count);
        check(order().find('e') == std::string::npos && std::find(all, all + count, ended) == all + count, "once it is over the game takes it out of the level's pass");
    }
    keeper.told.clear();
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
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-effect-in-level-" + std::to_string(std::random_device()()));
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        run_game(kLast + 1, input, *files, nullptr, &looks);
    }
    std::filesystem::remove_all(folder);
    const int wanted = pictures ? 104 : 81;
    std::printf("%d right, %d wrong\n", right, wrong);
    if (right != wanted || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == wanted && !wrong ? 0 : 1;
}
