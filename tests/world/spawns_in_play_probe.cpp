// The game itself, without a window, in the first level with the player. She is put into the areas of spawn groups, and what their points make is looked at: whose
// area she is in has its creatures, each one where its point says and of the kind it says, in the level, on, with a model; the others have none. Then she goes away and
// comes back, twice: the living are gone and there again; one that died is there again only after its group's pause. A script hears of each that is made. At last a gullugg flies along its path,
// is hit, dives at her, and goes around a wall back to it.
// With "all" every group of the level makes its creatures at once, wherever it is, and it prints what a step takes before and after. No test runs that.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card. The dump is MSR_DUMP's; saves go into a folder made for this.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

#include "app/run_game.h"
#include "check.h"
#include "game/collision/collider.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/graphics/draw_state.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_pass.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class.h"
#include "game/script/script_host.h"
#include "game/tunables/balance_file.h"
#include "game/world/actor_class.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/ai_path_following.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/gravitt_ai.h"
#include "game/world/gullugg_ai.h"
#include "game/world/hornoad_ai.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
#include "game/world/moheek_ai.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/start_point.h"
#include "platform/fs/storages.h"
#include "platform/gfx/settings_renderer.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr uint32_t kAsk = 60, kPut = 200, kMeasured = 120, kFlies = kPut + 620, kDives = kFlies + 95, kSeen = 100, kRound = kDives + kSeen + 1, kRoundFor = 150;
constexpr int kAcross = gfx::SettingsRenderer::kAcross, kLength = gfx::SettingsRenderer::kTopLength;
const char* const pictures = std::getenv("MSR_PICTURES");
bool all_at_once = false;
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

// Whether each of a group's creatures is where its point says, or near there if it is a hornoad, a moheek or a gravitt, as those walk about; and does what it says, in the level, on, with its model.
bool all_are_right(const CSpawnGroupComponent& group) {
    for (const EntityHandle& each : group.m_made) {
        CEntity* const one = each.get();
        const auto point = std::ranges::find_if(group.m_points, [&](const CSpawnPointComponent* its) { return one && its->entity->name == one->made_by; });
        if (!one || point == group.m_points.end() || (*point)->m_last.get() != one || (*point)->m_count != 1 || !(one->actor_class->name == (*point)->makes)) return false;
        const Vector3 wanted = (*point)->m_on_ground ? ground_under(*one, (*point)->entity->place.place()) : (*point)->entity->place.place(), at = one->place.place();
        const auto* const model = dynamic_cast<const CModelUpdaterComponent*>(one->way(Way::kModelUpdater));
        const bool walks = dynamic_cast<const CHornoadAIComponent*>(one->way(Way::kAI)) || dynamic_cast<const CGravittAIComponent*>(one->way(Way::kAI)), on_walls = dynamic_cast<const CMoheekAIComponent*>(one->way(Way::kAI));
        if (one->actor_class->name == StringId("rockicicle")) {     // it has let go since: straight down
            if (at.x != wanted.x || !(at.y < wanted.y - 1) || std::abs(at.z - wanted.z) > 0.01f || !one->on || !one->steps_taken) return false;
            continue;
        }
        if (walks || on_walls ? std::abs(at.x - wanted.x) > 500 || std::abs(at.y - wanted.y) > (on_walls ? 500 : 100) : at.x != wanted.x || std::abs(at.y - wanted.y) > 0.1f || at.z != wanted.z) return false;
        if (!one->on || one->group != game_entities().m_scenario || !one->steps_taken || !model || !model->m_held) return false;
    }
    return group.m_made.size() == size_t(group.m_there) && group.m_there == group.m_count;
}

void say(const CSpawnGroupComponent& group) {
    std::printf("  %s: %s, %s, she is %s, %zu points, made %d, there %d%s\n", group.entity->name.c_str(), group.entity->on ? "on" : "off", group.m_on ? "begun" : "not begun",
                group.m_player_inside ? "in it" : "outside", group.m_points.size(), group.m_count, group.m_there, group.m_again ? ", one after the other" : "");
    if (group.m_area) {
        group.m_area->find_bounds();
        const Bounds2& b = group.m_area->m_bounds;
        std::printf("    its area: %.0f %.0f to %.0f %.0f%s\n", double(b.least.x), double(b.least.y), double(b.most.x), double(b.most.y), group.entity->group ? "" : ", not in the level");
    }
    for (const EntityHandle& each : group.m_made)
        if (const CEntity* const one = each.get()) {
            const Vector3 at = one->place.place();
            std::printf("    %s at %.1f %.1f, %s, by %s\n", one->name.c_str(), double(at.x), double(at.y), one->on ? "on" : "off", one->made_by.c_str());
        }
}

// The group's three creatures.
void goes_and_comes(uint32_t frame, CEntity& samus, CSpawnGroupComponent& group, const Vector3& start) {
    constexpr uint32_t kGone = 20, kBack = 21, kKilled = 50, kGoneAgain = 100, kSoon = 120, kGoneLong = 150;   // of 1/30 second; a group looks every quarter
    static const Vector3 near{-750, 2100, start.z}, away{-3000, 2100, start.z};   // just outside its area
    static uint32_t back = 0;
    static EntityHandle dead;
    CSpawnPointComponent& point = *group.m_points[0];
    const auto counts = [&group](int made, int one, int two, int three) {
        return group.m_there == made && group.m_count == one + two + three && group.m_points[0]->m_count == one && group.m_points[1]->m_count == two && group.m_points[2]->m_count == three;
    };
    if (frame == 1) samus.put_at(away);
    if (frame == kGone) {
        const auto* const kept = g_entity_store->has(point.makes) ? g_entity_store->kept().find(point.makes)->value : nullptr;
        check(counts(0, 0, 0, 0) && group.m_made.empty(), "when she has left, its creatures are gone, and count as never made");
        check(kept && kept->at_rest == int32_t(kept->rows.size()), "they are in the store again");
        point.m_tells.set("CurrentScenario.OnTest");
        check(!luaL_dostring(lua::g_state, "told = 0  CurrentScenario.OnTest = function(point, creature) if point and creature and point ~= creature then told = told + 1 end end"), "a function for the script");
    }
    if (frame == kBack) samus.put_at(near);
    if (frame == kKilled) {
        check(counts(3, 1, 1, 1) && all_are_right(group), "as she comes back they are there at once");
        lua_getglobal(lua::g_state, "told");
        check(lua_tonumber(lua::g_state, -1) == 1, "the script's function was called with the point and its creature");
        lua_pop(lua::g_state, 1);
        save("back");
        dead = point.m_last;
        if (CLifeComponent* const life = dead.get() ? life_of(*dead.get()) : nullptr) life->die(true, true);
        check(point.m_died && group.m_there == 2 && group.m_made.size() == 2 && group.m_count == 3, "one that dies isn't there any more, but still counts as made");
    }
    if (frame == kGoneAgain) {
        check(group.m_there == 2, "while she stays there is no other");
        check(!dead.get(), "the action of its death took it away");
        samus.put_at(away);
    }
    if (frame == kSoon) check(!group.m_player_inside && group.m_made.empty() && group.m_count == 1, "she leaves, and only the dead one still counts"), samus.put_at(near);
    if (frame == kSoon + 20) check(counts(2, 1, 1, 1), "as she comes back soon only the two that lived are there"), save("one_died");
    if (frame == kGoneLong) samus.put_at(away), back = kGoneLong + uint32_t(group.m_pause * 30) + 20;
    if (back && frame == back) samus.put_at(near);
    if (back && frame == back + 20) {
        check(group.m_pause == 10 && counts(3, 2, 1, 1) && !point.m_died, "when she has been away for the group's 10 seconds, there are three again");
        const CLifeComponent* const life = point.m_last.get() ? life_of(*point.m_last.get()) : nullptr;
        check(life && !life->is_dead() && life->life() == life->most(), "with all its life");
        save("returned");
        samus.put_at(start);
    }
    if (back && frame == back + 40)
        check(!group.entity->group && !group.m_player_inside && group.m_made.empty(), "moved to another sub-area, too fast for the group to look, she leaves it all the same");
}

// Behind the place where three creatures come on their own is one of those that come one after the other.
// Someone behind a creature takes 1 from its life. Whether that hurt it.
bool hit_from(CEntity& behind, CEntity& creature, Hit* hit) {
    const Vector3 at = creature.place.place();
    behind.place.put_at({at.x + (creature.place.angles().y > 0 ? -100.0f : 100.0f), at.y, at.z});
    hit->m_damage = 1, hit->m_by = &behind, hit->m_kinds = kPowerBeam;
    return life_of(creature)->hit(*hit) == HitResult::kHurt;
}

void looks_at_one(uint32_t frame, CEntity& samus) {
    constexpr uint32_t kThere = kPut + 60, kMoved = kThere + 2, kStands = kMoved + 3;
    static const Vector3 start = samus.place.place();
    static CSpawnPointComponent* point = nullptr;
    if (frame == kPut) {
        const auto all = groups();
        size_t points = 0;
        for (const CSpawnGroupComponent* const each : all) points += each->m_points.size();
        std::printf("%zu groups, %zu points\n", all.size(), points);
        check(all.size() == 37 && std::ranges::all_of(all, [](const auto* each) { return !each->m_points.empty() && each->m_area && each->m_area->m_shape; }), "each group has points, and an area");
        check(std::ranges::none_of(all, [](const auto* each) { return each->m_player_inside || each->m_count; }), "on her ship she is in none, and none has made anything");
        check(std::ranges::any_of(all, [](const auto* each) { return each->m_on; }), "but those of the sub-area have begun");
        samus.put_at({-750, 2100, start.z});
    }
    if (frame == kThere) {
        std::vector<const CSpawnGroupComponent*> in;
        for (const CSpawnGroupComponent* const each : groups()) {
            if (each->m_player_inside) in.push_back(each), say(*each);
            else if (each->m_count) check(false, "a group that she isn't in has made something");
        }
        check(in.size() == 2 && all_are_right(*in[0]) && all_are_right(*in[1]), "she is in two areas, and what they made is where its points say");
        if (in.size() != 2) return;
        check(!in[0]->m_again && in[0]->m_there == 3 && in[0]->m_points.size() == 3, "one group has a creature from each of its three points");
        check(in[1]->m_again && in[1]->m_most_at_once == 1 && in[1]->m_there == 1, "the other makes one after the other, and has the one that it may have at once");
        save("creatures");
        CEntity* const hornoad = in[0]->m_points[0]->m_last.get();
        const auto* const model = hornoad ? dynamic_cast<const CModelUpdaterComponent*>(hornoad->way(Way::kModelUpdater)) : nullptr;
        check(model && !model->is_out_of_view(), "the nearest is in the picture");
        if (CEntity* const other = in[0]->m_points[1]->m_last.get()) {
            CEntity behind;
            Hit hit;
            const float angle = other->place.angles().y;
            check(hit_from(behind, *other, &hit) && !hit.m_turned && other->place.angles().y == angle && has_action(*other, "turn180"), "another, hit from behind, leaves it to its AI to turn, by an action");
        }
        point = in[0]->m_points[2];                  // of one on a wall, that stays there
        CEntity* const stays = point->m_last.get();
        if (stays) point->m_needs_room = true, check(!point->may_make(-1.0f), "a point that needs room makes no other where it stands");
        if (stays) stays->put_at({stays->place.place().x, stays->place.place().y + 1000, 0});
    }
    if (!point) return;
    if (frame == kMoved) {
        check(point->may_make(-1.0f), "but it would when that is gone");
        samus.put_at({point->entity->place.place().x, point->entity->place.place().y, start.z});
    }
    if (frame == kStands) {
        point->spawn_group()->m_since_made = 5;
        check(!point->may_make(-1.0f) && point->spawn_group()->m_since_made == 0, "nor where she stands: then its group begins to count again");
        point->m_needs_room = false;
        check(point->may_make(-1.0f), "one that needs no room would");
    }
    if (frame > kStands) goes_and_comes(frame - kStands, samus, *point->spawn_group(), start);
}

// She stands below a gullugg of the first level, and it flies along the path that the level's script gave it.
void sees_one_fly(uint32_t frame, CEntity& samus) {
    static const StringId kPath("GulluggPath_007"), kGroup("SpawnGroup036");
    static Vector3 before{0, 0, 0};
    const auto all = groups();
    const auto group = std::ranges::find_if(all, [](const auto* each) { return each->entity->name == kGroup; });
    if (group == all.end()) return;
    if (frame == 0) {
        life_of(samus)->m_cannot_be_hurt = false;
        const Vector3 at = (*group)->m_points[0]->entity->place.place();
        samus.put_at({at.x + 265, at.y - 100, samus.place.place().z});              // she falls to where it doesn't touch her
    }
    if (frame != 60 && frame != 90) return;
    CEntity* const flies = (*group)->m_points[0]->m_last.get();
    const auto* const goes = flies ? dynamic_cast<const CAINavigationComponent*>(flies->way(Way::kAINavigation)) : nullptr;
    const auto* const mode = goes ? dynamic_cast<const FollowingMode*>(goes->mode()) : nullptr;
    const LevelPath* const path = mode && mode->m_follow.path ? *mode->m_follow.path : nullptr;
    const Vector3 at = flies ? flies->place.place() : Vector3{0, 0, 0};
    if (frame == 60) {
        Vector3 root{0, 0, 0}, none{1, 2, 3};
        check(path && path->name == kPath, "a gullugg takes its path");
        check(flies && place_of_joint(*flies, StringId("DC_Root"), &root) && std::abs(root.x - at.x) < 0.1f && std::abs(root.y - at.y) < 0.1f, "the root of its model is where it is");
        check(flies && !place_of_joint(*flies, StringId("Nobody"), &none) && none.x == 1, "and it has no joint of another name");
        before = at;
        save("flies");
        CLifeComponent* const life = flies ? life_of(*flies) : nullptr;
        if (!life) return;
        const float angle = flies->place.angles().y, had = life->life();
        CEntity behind;
        Hit hit;
        check(hit_from(behind, *flies, &hit) && life->life() == had - 1 && !hit.m_turned && flies->place.angles().y == angle, "hit from behind it loses energy, and looks where it did");
    } else {
        const float x = at.x - before.x, y = at.y - before.y, far = std::sqrt(x * x + y * y);
        auto* const ai = flies ? dynamic_cast<CAIComponent*>(flies->way(Way::kAI)) : nullptr;
        float so_far = 0;
        check(ai && ai->m_since_hurt > 0.8f && ai->m_since_impact > 0.7f && ai->m_values.get(CAIComponent::section(), StringId("fAccumulatedDamage"), &so_far) && so_far == 1,
              "its AI has heard of that, when and how much");
        check(path && mode->m_before >= 0 && far > 250 && far < 310, "a second later it has come on along it, as fast as its settings say");
        save("flies_on");
    }
}

// The same gullugg. She stands on the ground below its path, on its left; it shows that it will dive at her, does, hurts her, and goes back to its path.
void sees_one_dive(uint32_t frame, CEntity& samus) {
    static const StringId kGroup("SpawnGroup036");
    static const char* const kActions[] = {"attackleftinit", "attackleft", "attackleftend", "relax"};
    static uint32_t shown = 0, since[4] = {};
    static float energy = 0, taken = 0;
    static bool straight = true, back = false;
    static Vector3 before{0, 0, 0};
    const auto all = groups();
    const auto group = std::ranges::find_if(all, [](const auto* each) { return each->entity->name == kGroup; });
    if (group == all.end()) return;
    const Vector3 from = (*group)->m_points[0]->entity->place.place();
    if (frame == 0) return samus.put_at(ground_under(samus, {from.x + 150, from.y, samus.place.place().z}));
    const CEntity* const flies = (*group)->m_points[0]->m_last.get();
    const auto* const ai = flies ? dynamic_cast<const CGulluggAIComponent*>(flies->way(Way::kAI)) : nullptr;
    const auto* const part = flies ? dynamic_cast<const CAIAttackComponent*>(flies->way(Way::kAIAttack)) : nullptr;
    const CLifeComponent* const life = life_of(samus);
    if (!ai || !part || !life) return check(false, "the gullugg and she live");
    const Vector3 at = flies->place.place();
    if (shown < 4 && (shown == 0 || shown == 3 || part->m_attack) && plays_action(*flies, kActions[shown])) {
        if (shown == 0) energy = life->life();
        if (shown < 3 || !part->m_attack) {
            since[shown] = frame;
            save(std::string("dive_") + kActions[shown++]);
        }
    }
    if (shown == 2 && frame > since[1] + 2) {        // along the line that it chose as it began
        const Vector3 &a = ai->m_dive.m_from, &b = ai->m_dive.m_to;
        const float x = b.x - a.x, y = b.y - a.y, across = (x * (at.y - before.y) - y * (at.x - before.x)) / std::sqrt(x * x + y * y);
        straight = straight && std::abs(across) <= 5;
        if ((frame - since[1]) % 4 == 0) save("dives_" + std::to_string(frame - since[1]));
    }
    if (shown > 0 && !(taken > 0) && life->life() < energy) taken = energy - life->life(), save("dive_hurts");
    if (shown == 4 && ai->m_is_on_path) back = true;
    before = at;
    if (frame != kSeen) return;
    std::printf("  it shows it at %u, dives at %u, ends at %u and %u; she loses %.1f\n", since[0], since[1], since[2], since[3], double(taken));
    check(shown == 4 && since[0] < since[1] && since[1] < since[2] && since[2] < since[3], "it shows that it will dive, dives, and ends that");
    check(straight, "it dives in a straight line");
    check(taken > 0, "that takes energy from her");
    check(back && ai->m1A4 > 0 && !part->m_attack, "then it goes back to its path, and doesn't attack again at once");
}

// The same gullugg is put behind a wall, where it sees her, and told to take its path. It goes there around the wall, and doesn't dive at her on that way, though it may attack again.
void goes_round(uint32_t frame, CEntity& samus) {
    static const StringId kGroup("SpawnGroup036");
    static constexpr uint32_t kPutThere = 30;
    static uint32_t could = 0, there = 0;
    static bool dives = false;
    const auto all = groups();
    const auto group = std::ranges::find_if(all, [](const auto* each) { return each->entity->name == kGroup; });
    if (group == all.end() || there) return;
    if (frame == 0) return samus.put_at(ground_under(samus, {5050, -4900, samus.place.place().z}));
    if (frame < kPutThere) return;
    CEntity* const flies = (*group)->m_points[0]->m_last.get();
    auto* const goes = flies ? dynamic_cast<CAINavigationComponent*>(flies->way(Way::kAINavigation)) : nullptr;
    const auto* const mode = goes ? dynamic_cast<const FollowingMode*>(goes->mode()) : nullptr;
    auto* const ai = flies ? dynamic_cast<CGulluggAIComponent*>(flies->way(Way::kAI)) : nullptr;
    const auto* const part = flies ? dynamic_cast<const CAIAttackComponent*>(flies->way(Way::kAIAttack)) : nullptr;
    if (frame == kPutThere) {
        if (!mode || !ai || !part || part->m_attack) return check(false, "the gullugg follows its path");
        flies->put_at({4900, -4850, 0});
        ai->m1A4 = 0.2f;                             // its AI hears only in the next step that it isn't on its path
        NavigationOrder again;
        again.kind = NavigationOrder::Kind::kFollowPath;
        again.follow.path = mode->m_follow.path;
        goes->order(again, false);
        CircleShape as_wide_as_it;
        as_wide_as_it.m_radius = 60;
        const auto wall = [&](const Vector3& to) {
            const Vector3 from = flies->place.place();
            return g_level_shapes->m_space.test_way(3, as_wide_as_it, place_and_scale({from.x, from.y, 0}, {1, 1, 1}), {to.x - from.x, to.y - from.y}, nullptr);
        };
        const LevelPath* const path = *mode->m_follow.path;
        check(mode->m_at == -3 && mode->m_way_to_path.size() == 4 && mode->m_first >= 0 && wall(path->lines[0][size_t(mode->m_first)]) && !wall(mode->m_way_to_path[1]),
              "a gullugg with a wall before its path finds a way around it");
        return;
    }
    dives = dives || !mode || (part && part->m_attack);
    if (mode && ai && mode->m_at < 0) {
        const Vector3 at = flies->place.place(), her = samus.place.place();
        const float x = at.x - her.x, y = at.y - her.y, far = std::sqrt(x * x + y * y);
        could += !(ai->m1A4 > 0) && far > 50 && far < 550;
    }
    if ((frame - kPutThere) % 15 == 1) save("goes_round_" + std::to_string(frame - kPutThere));
    if (mode && mode->m_at >= 0) there = frame - kPutThere;
    if (!there && frame != kRoundFor) return;
    std::printf("  it is on its path after %u steps, and near enough to her to dive in %u of them\n", there, could);
    check(there > 60 && !dives && could > 30, "it goes that way to its path, and doesn't dive at her on it");
}

double seconds_of_work() { return double(std::clock()) / CLOCKS_PER_SEC; }

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    static double began = 0;
    if (frame == kPut) {
        g_renderer = &keeper;
        if (CLifeComponent* const life = life_of(*samus)) life->m_cannot_be_hurt = true;    // the hornoads jump at her
        began = seconds_of_work();
    }
    if (all_at_once) {
        if (frame == kPut + kMeasured) {
            std::printf("a step takes %.2f ms\n", (seconds_of_work() - began) * 1000 / kMeasured);
            size_t made = 0;
            for (CSpawnGroupComponent* const each : groups()) {
                if (!each->entity->group) game_entities().m_scenario->add(each->entity);
                each->entity->turn(true);
                for (CSpawnPointComponent* const point : each->m_points) point->use_file(), point->entity->turn(true);
                each->begin();
                each->player_is(true);
                if (!each->m_count && each->m_again) each->step(1.0f);
                made += each->m_made.size();
            }
            std::printf("%zu groups have made %zu\n", groups().size(), made);
            for (const CSpawnGroupComponent* const each : groups())
                for (const CSpawnPointComponent* const point : each->m_points)
                    if (!point->m_count) std::printf("  none by %s: %s, at rest %d\n", point->entity->name.c_str(), point->makes.c_str(), g_entity_store->has(point->makes) ? int(g_entity_store->kept().find(point->makes)->value->at_rest) : -1);
        }
        if (frame == kPut + kMeasured + 30) began = seconds_of_work();
        if (frame == kPut + 2 * kMeasured + 30) {
            std::printf("a step takes %.2f ms\n", (seconds_of_work() - began) * 1000 / kMeasured);
            for (const CSpawnGroupComponent* const each : groups()) say(*each);
        }
    } else {
        looks_at_one(frame, *samus);
        if (frame >= kFlies && frame < kDives) sees_one_fly(frame - kFlies, *samus);
        if (frame >= kDives) sees_one_dive(frame - kDives, *samus);
        if (frame >= kRound) goes_round(frame - kRound, *samus);
    }
    keeper.told.clear();
}

}  // namespace

// The run asks this one each step what is pressed; here it looks instead.
msr::MadeUpInput::~MadeUpInput() = default;
void msr::MadeUpInput::step(uint32_t frame, PcInput&) { at_step(frame); }

int main(int count, char** given) {
    all_at_once = count > 1 && std::string(given[1]) == "all";
    if (pictures && !start_unseen()) return 1;
    const char* const dump = std::getenv("MSR_DUMP");
    std::string why;
    const auto rom = dump ? open_dump_files(dump, &why) : nullptr;
    if (!rom) return std::fprintf(stderr, "MSR_DUMP can't be read: %s\n", why.c_str()), 1;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("msr-spawns-in-play-" + std::to_string(std::random_device()()));
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    {
        const auto saves = open_save_files(folder.string() + "/");
        const auto files = file::start_files(rom.get(), saves.get());
        build_classes();
        if (!files->sets_read || !load_tunables(files->devices)) return std::fprintf(stderr, "the dump's files can't be read\n"), 1;
        PcInput input{ControlSettings{}};
        MadeUpInput looks{{}};
        run_game(all_at_once ? kPut + 2 * kMeasured + 40 : kRound + kRoundFor + 1, input, *files, nullptr, &looks);
    }
    std::filesystem::remove_all(folder);
    std::printf("%d right, %d wrong\n", right, wrong);
    if (all_at_once) return wrong ? 1 : 0;
    if (right != 38 || wrong) std::fprintf(stderr, "%s%d right, %d wrong\n", wrong_ones.c_str(), right, wrong);
    return right == 38 && !wrong ? 0 : 1;
}
