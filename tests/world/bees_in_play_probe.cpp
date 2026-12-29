// The game itself, without a window, with a swarm of bees of Area 3. While Samus isn't there they wait at the end of their path. Then they come in a row, and again and again four of them turn red, rise and dive
// through her. A beam takes one, and as their groups die the others close up, until the swarm is gone. The test puts her where they are, and makes up the hits.
#include <algorithm>
#include <cstdlib>
#include <string>

#include "by_keys.h"

#include "game/graphics/picture_pool.h"
#include "game/world/bee_swarm.h"
#include "game/world/billboard_component.h"
#include "game/world/billboard_group.h"
#include "game/world/collision_component.h"
#include "game/world/scenario.h"

namespace {

constexpr Vector2 kMade{3605, 13500};                // where its point is
constexpr Vector2 kStands{2600, 13400};              // from there down to the ground

struct Swarm {
    CEntity* own = nullptr;
    CBeeSwarmControllerComponent* bees = nullptr;
    explicit operator bool() const { return bees; }
};
Swarm swarm() {
    for (const EntityPointer& each : game_entities().m_scenario->m_inside)
        if (CEntity* const one = each.get(); one && !one->is_going && one->actor_class && one->actor_class->name == StringId("beeswarm")) return {one, dynamic_cast<CBeeSwarmControllerComponent*>(swarm_controller_of(*one))};
    return {};
}
int left(const Swarm& it) {
    int all = 0;
    for (const auto& each : it.bees->m_groups) all += each.m_left;
    return all;
}
std::vector<Vector3> places(const Swarm& it) {       // of the groups that are left
    std::vector<Vector3> all;
    for (const BillboardGroup& each : it.bees->m_billboards->m_groups)
        if (each.m_shown) all.push_back(each.place());
    return all;
}
void is_well() { life_of(her())->set_most(499), life_of(her())->set_life(499, false); }

const Part kParts[] = {
    {"she is far", 900, [](uint32_t since) {         // near its point only until it is made, and then to the right of where they fight
        is_well();
        const Swarm it = swarm();
        if (since < 20) return her().put_at({kMade.x, kMade.y, here().z}), false;
        if (!it) check(false, "there is a swarm"), std::exit(1);
        her().put_at({kMade.x + 900, kMade.y + 300, here().z});
        if (since == 20) check(it.bees->m_groups.size() == 15 && left(it) == 75, "there are fifteen groups of five bees");
        if (since < 300) return false;
        const auto all = places(it);
        const Vector3 end = it.bees->m_logic_path->lines[0].front();
        std::printf("  they are at %.0f to %.0f, the end of their path at %.0f\n", double(std::ranges::min(all, {}, &Vector3::x).x), double(std::ranges::max(all, {}, &Vector3::x).x), double(end.x));
        check(it.bees->m_she_is_out && !it.bees->m_attacks && std::ranges::all_of(all, [&end](const Vector3& each) { return std::hypot(each.x - end.x, each.y - end.y) < 150; }), "as long as she isn't where they fight they wait at the end that is farthest from her");
        return true;
    }},
    {"they come", 300, [](uint32_t since) {
        is_well();
        static float widest = 0;
        if (!since) stands_at(her(), kStands.x, kStands.y);
        const Swarm it = swarm();
        const auto all = places(it);
        widest = std::max(widest, std::ranges::max(all, {}, &Vector3::x).x - std::ranges::min(all, {}, &Vector3::x).x);
        if (since == 6 || since == 12 || since == 18) save("come" + std::to_string(since));
        const float x = all[0].x;
        if (std::fabs(x - here().x) > 60 && !it.bees->m_attacks) return false;
        std::printf("  after %u steps they are over her, the row was %.0f long at most\n", since, double(widest));
        check(widest > 200, "they fly to her in a row");
        return true;
    }},
    {"they attack", 900, [](uint32_t since) {
        static float before = 0, nearest = 0;
        static uint32_t states = 0, reddest = 0, most = 0, ended = 0;
        using State = CBeeSwarmControllerComponent::State;
        const Swarm it = swarm();
        const auto& attack = it.bees->m_attack;
        if (!since) nearest = 1e6f;
        if (attack.m_state != State::kNone) {
            if (!(states >> int(attack.m_state) & 1)) std::printf("  %u: phase %d, group %d at %.0f %.0f, %d of the row\n", since, int(attack.m_state), attack.m_group, double(attack.m_place.x), double(attack.m_place.y), it.bees->m_links[size_t(attack.m_group)].m_count);
            states |= 1u << int(attack.m_state);
            const auto& groups = it.bees->m_billboards->m_groups;
            most = std::max(most, uint32_t(it.bees->m_links[size_t(attack.m_group)].m_count));
            uint32_t red = 0;
            for (const BillboardGroup& each : groups) red += each.m_pictures[0]->m_color_now[1] < 0.6f;
            reddest = std::max(reddest, red);
            const Vector3 first = groups[size_t(attack.m_group)].place();
            nearest = std::min(nearest, std::hypot(first.x - here().x, first.y - here().y - 90));
            if (since % 3 == 0) save("attack" + std::to_string(since));
        }
        before = std::max(before, 499 - energy());
        is_well();
        if (!states || it.bees->m_attacks) return ended = 0, false;
        if (++ended < 30) return false;
        std::printf("  %u groups at most, %u of them red; one came as near as %.0f and took %.0f\n", most, reddest, double(nearest), double(before));
        check((states & 0x5E) == 0x5E, "some rise, dive, go along the path, fly back up and join the others");
        check(most == 4 && reddest == 4, "they are four, and red");
        check(nearest < 120 && before > 0, "they fly right through her, and hurt her");
        return true;
    }},
    {"a beam", 300, [](uint32_t since) {
        is_well();
        const Swarm it = swarm();
        static int before = 0;
        if (since == 0) {
            before = left(it);
            BillboardGroup& group = it.bees->m_billboards->m_groups[3];
            const Vector3 at = group.m_pictures[0]->place_now();
            Hit hit;
            hit.m_damage = 10, hit.m_kinds = kPowerBeam, hit.m_by = &her();
            hit.m_touched = dynamic_cast<CCollisionComponent&>(*it.own->way(Way::kCollision)).m_rows[3].m_collider.get();
            hit.m_contact.m_at = {at.x - 80, at.y, at.z}, hit.m_contact.m_toward = {1, 0, 0}, hit.m_contact.m_says = Contact::kAt | 0x28;
            life_of(*it.own)->hit(hit);
        }
        if (since == 4) save("beam");
        if (since < 20) return false;
        check(left(it) == before - 1, "a beam takes one of them");
        return true;
    }},
    {"they die", 900, [](uint32_t since) {           // a group after the other, of what takes all of one, the first of the row among them
        is_well();
        static int32_t groups = 15;
        static bool follows = true;
        const Swarm it = swarm();
        if (!it) return check(groups == 0 && follows, "with each group that dies the row closes up, and with the last the swarm is gone"), true;
        if (since % 8 != 0 || !groups) return false;
        const auto& links = it.bees->m_links;
        const auto first = std::ranges::find_if(links, [](const auto& each) { return each.m_leads && each.m_next >= 0; });
        const auto which = size_t(first - links.begin());
        Hit hit;
        hit.m_damage = 1000, hit.m_kinds = kPowerBomb, hit.m_by = &her();
        hit.m_touched = dynamic_cast<CCollisionComponent&>(*it.own->way(Way::kCollision)).m_rows[which].m_collider.get();
        life_of(*it.own)->hit(hit), --groups;
        int32_t in_rows = 0;
        for (const auto& each : links) in_rows += each.m_leads && each.m_next >= 0 ? each.m_count : 0;
        follows = follows && in_rows == groups;
        if (groups == 8) save("fewer");
        return false;
    }},
};
const std::span<const Part> parts = kParts;

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s030_area3"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == parts.size()) return;
    const Part& part = parts[now];
    if (frame - began >= part.most) {
        check(false, std::string(part.name) + ": it takes too long");
        now = parts.size();
        return;
    }
    if (!part.step(frame - began)) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main() {
    static_cast<void>(&alpha), static_cast<void>(&fight_is_on);
    return play(5000, 9);
}
