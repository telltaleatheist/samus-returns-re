// The game itself, without a window, with the end of the first Metroid. Samus comes past where the checkpoint before it is prepared and to its introduction, and the fight begins. She dies in it: she is back at
// the start point before it, and it begins again. Then missiles take all its life: it dies, she can neither act nor be hurt meanwhile, the door opens, where it was made knows that it is dead, and the level's
// part around it changes as its script says. It stays dead at the checkpoint after it, and after a save and Continue.
#include "alpha_in_play.h"

#include "game/engine/game_modes.h"
#include "game/menus/ingame_menu.h"
#include "game/world/boss_checkpoints.h"
#include "game/world/player_life.h"

namespace {

CEntity& her() { return *game_entities().m_player.get(); }
CIngameMenu* play_menu() { return static_cast<CIngameMenu*>(static_cast<IngameMode*>(g_game->find_mode(String("INGAME")))->m_menu.get()); }
bool is_ignored() { return dynamic_cast<const CInputComponent*>(her().way(Way::kInput))->is_input_ignored(); }

void put_at(const char* place) {
    const CEntity* const its = thing(place);
    check(its, std::string("the level has ") + place);
    if (its) her().put_at(ground_under(her(), its->place.place()));
}

bool is_near(const char* place) {
    const CEntity* const its = thing(place);
    const Vector3 at = her().place.place();
    return its && std::hypot(its->place.place().x - at.x, its->place.place().y - at.y) < 60;
}

std::string start_of(GameObject::Kept which) {
    String its("");
    g_game->kept(which).get(StringId("PLAYER").hash(), StringId("StartPoint"), &its);
    return its.c_str();
}

StringId its_class;

int32_t count() {
    int32_t its = 0;
    g_game->m_board.get(StringId("DEFEATED_ENEMIES").hash(), its_class, &its);
    return its;
}

int32_t deaths() {
    int32_t its = 0;
    g_game->m_board.get(section_of_level(), StringId("entity_SG_Alpha_001_deaths"), &its);
    return its;
}

std::string setup_there() {
    String its("");
    g_game->m_board.get(section_of_level(), StringId("collision_camera_010_CurrentSetupId"), &its);
    return its.c_str();
}

// A shot that it is open to from one side at least.
void shoot_door() {
    auto& life = dynamic_cast<CDoorLifeComponent&>(*life_of(*thing("Door013")));
    Hit hit;
    hit.m_damage = 100, hit.m_kinds = life.m_opens_from_left ? life.m_opens_from_left : life.m_opens_from_right;
    hit.m_by = &her();
    hit.m_contact.m_says = Contact::kNormal, hit.m_contact.m_normal = {life.m_opens_from_left ? -1.0f : 1.0f, 0, 0};
    life.hit(hit);
}

bool begins_fight(uint32_t since, const std::string& when) {
    if (since == 0) put_at("TG_SetCheckpoint_001_Alpha_001");
    if (since == 30) put_at("TG_Intro_Alpha");
    const Alpha it = since > 30 ? alpha() : Alpha{};
    if (!it || !it.ai->m_fights || is_ignored()) return false;
    check(fight_is_on(it) && it.life->life() == 700, when + ": the fight is on, with all its life");
    check(start_of(GameObject::Kept::kCheckpoint) == "ST_SG_Alpha_001", when + ": the checkpoint is the one before the fight");
    return true;
}

// Nothing of it is there, and nothing of a fight begins.
bool finds_it_dead(uint32_t since, const std::string& when) {
    if (since == 0) put_at("TG_SetCheckpoint_001_Alpha_001");
    if (since == 30) put_at("TG_Intro_Alpha");
    if (since < 150) return false;
    check(!alpha() && deaths() == 1 && count() == 1, when + ": it is dead, and counted");
    check(door_is(CDoorLifeComponent::State::kClosed) && !fight_camera() && !is_ignored(), when + ": no fight begins, and the door isn't locked");
    check(setup_there() == "PostAlpha_001", when + ": the part around it is as after the fight");
    return true;
}

// One after another; each is over when it says so.
struct Part {
    const char* name;
    uint32_t most;                                   // steps
    bool (*step)(uint32_t since);
};
uint32_t died = 0;
Vector3 fell, thrown;

const Part kParts[] = {
    {"the fight begins", 400, [](uint32_t since) { return begins_fight(since, "first"); }},
    {"she dies in it", 400, [](uint32_t since) {
        CLifeComponent& life = *life_of(her());
        if (since == 0) shoot(alpha(), kMissile, "core");
        if (since == 30) life.die(true, false);
        if (since < 60 || life.is_dead()) {
            if (play_menu()->m_state == CIngameMenu::kAfterDeath && !play_menu()->m_is_changing) play_menu()->go_to_state(CIngameMenu::kResting, true, false, false);
            return false;
        }
        return true;
    }},
    {"she is back", 200, [](uint32_t since) {
        if (since < 60) return false;
        check(is_near("ST_SG_Alpha_001"), "she is back before the fight");
        check(!alpha() && door_is(CDoorLifeComponent::State::kClosed) && deaths() == 0, "it isn't there yet, and the door isn't locked");
        return true;
    }},
    {"the fight begins again", 400, [](uint32_t since) { return begins_fight(since, "again"); }},
    {"it dies", 300, [](uint32_t since) {
        const Alpha it = alpha();
        if (since == 0) stands_at(her(), -3000, -9900);
        if (since == 20) shoot_door();
        if (since == 28) save("alpha_fight");
        if (since == 29) check(door_is(CDoorLifeComponent::State::kLocked), "no shot opens the door meanwhile");
        if (since == 30) {
            for (int i = 0; i < 6; ++i) shoot(it, kMissile, "core");
            its_class = it.ai->own()->m_defeated_class;
            check(it.life->life() == 100 && !it.life->is_dead(), "with six missiles it still lives");
            shoot(it, kMissile, "core");
            died = since, fell = it.at();
            check(it.life->is_dead() && is_ignored() && life_of(her())->m_only_reacts, "the seventh kills it; she can't act, and nothing hurts her");
            check(door_is(CDoorLifeComponent::State::kLocked) && deaths() == 0, "its door is still locked, and nobody has been told");
        }
        if (since == 45 && it) {
            thrown = {it.at().x - fell.x, it.at().y - fell.y, 0};
            const Vector3 hers = her().place.place();
            check(thrown.x * (fell.x - hers.x) + thrown.y * (fell.y - hers.y) > 0, "it is thrown away from her");
        }
        if (since > 30 && since % 15 == 0) save("alpha_dies_" + std::to_string(since));
        if (since <= 30 || (it && !it.own->is_going)) return false;
        std::printf("  it was thrown by %.0f %.0f, and is gone %u steps after its death\n", double(thrown.x), double(thrown.y), since - died);
        return true;
    }},
    {"after it", 100, [](uint32_t since) {
        if (since < 20) return false;
        check(!is_ignored() && !life_of(her())->m_only_reacts, "she can act and be hurt again");
        check(door_is(CDoorLifeComponent::State::kClosed) && !fight_camera(), "the door is no longer locked, and the usual camera is back");
        check(deaths() == 1, "where it was made knows that it is dead");
        check(start_of(GameObject::Kept::kCheckpoint) == "ST_Alpha_001_Checkpoint", "the checkpoint is the one after the fight");
        shoot_door();
        return true;
    }},
    {"the level's setup", 200, [](uint32_t since) {
        if (since == 10) check(door_is(CDoorLifeComponent::State::kOpen), "a shot opens the door again");
        if (since == 0) check(setup_there() != "PostAlpha_001", "the part around it is as it was"), put_at("TG_Alpha_001_Dead");
        if (since < 60) return false;
        check(setup_there() == "PostAlpha_001", "where its script asks, that part changes");
        return true;
    }},
    {"a save", 200, [](uint32_t since) {
        if (!since) check(g_game->save(String("AProbe"), String("StartPoint0"), true, {}), "the game is saved");
        if (since < 60) return false;
        check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files");
        return true;
    }},
    {"after Continue", 300, [](uint32_t since) { return since < 100 ? false : finds_it_dead(since - 100, "after Continue"); }},
};

void at_step(uint32_t frame) {
    GameObject& game = *g_game;
    if (frame == kAsk) {
        game.begin_profile(String("profile0"));
        check(script::call("Init.InitGameBlackboard") && script::call("Game.SaveNewGame"), "the game's scripts begin a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;            // the game would restart first
    }
    if (frame == kPut) g_renderer = &keeper;
    static size_t now = 0;
    static uint32_t began = kPut;
    keeper.told.clear();
    if (frame < kPut || !game_entities().m_player.get() || now == std::size(kParts)) return;
    const Part& part = kParts[now];
    const bool late = frame - began >= part.most;
    if (late) check(false, std::string(part.name) + ": it takes too long");
    const bool over = late || part.step(frame - began);
    if (!over) return;
    std::printf("-- %s: %u steps\n", part.name, frame - began);
    ++now, began = frame + 1;
}

}  // namespace

int main() { return play(1180, 39); }
