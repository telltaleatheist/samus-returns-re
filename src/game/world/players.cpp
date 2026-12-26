#include "game/world/players.h"

#include <cstdio>
#include <string>

#include "game/engine/game_object.h"
#include "game/file/pack_manager.h"
#include "game/script/script_host.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/actor_classes.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading_steps.h"
#include "game/world/player_in_water.h"

namespace msr::game {
namespace {

constexpr char kSamus[] = "samus", kBall[] = "morphball", kZero[] = "samuszerolow";   // of the three, *0x00705114 and *0x00705118 name two

const StringId& suit(bool fusion, int which) {   // @ 0x0070511C
    static const StringId kSuits[2][4] = {
        {StringId("packs/players/common.pkg"), StringId("packs/players/power.pkg"), StringId("packs/players/varia.pkg"), StringId("packs/players/gravity.pkg")},
        {StringId("packs/players/common_fusion.pkg"), StringId("packs/players/power_fusion.pkg"), StringId("packs/players/varia_fusion.pkg"),
         StringId("packs/players/gravity_fusion.pkg")}};
    return kSuits[fusion][which];
}

StringId own_pack(const char* ending) { return StringId((std::string("packs/players/") + kSamus + ending).c_str()); }
StringId lasting_pack() { return own_pack(".pkg"); }
StringId making_pack() { return own_pack("_discardables.pkg"); }

CEntity* make(EntityLists& lists, ActorClasses& classes, const char* actor, const char* name) {
    // The flags: 0x00706AF4, set by 0x0062D000.
    CEntity* const made = make_entity(lists, name, classes.use(StringId(actor)), kListed | kBeginsPlay | kFromStore | kWaitsForGroup);
    // FIX (A): the original goes on with null.
    if (!made) std::fprintf(stderr, "A player isn't made, as its file can't be read: %s\n", actor);
    if (made) made->make_kept_calls();
    return made;
}

void mark_player(CEntity& entity) {
    entity.m38 |= 8;
    entity.steps_with_enemies = true;
}

void drop(EntityLists& lists, CEntity& entity) {
    lists.delete_later(entity);
    lists.delete_those_going();
}

}  // namespace

void make_players(GameObject& game, EntityLists& lists, ActorClasses& classes, file::PackManager& packs) {
    choose_difficulty(game);
    drop_players(lists, classes);
    mount_suits(packs, game.m_fusion);
    mount_player_packs(game, packs, false, true);
    let_play(lists, make_samus(lists, classes));
    make_ball(lists, classes);
    make_zero(lists, classes);
    fill_entity_store();
    unmount_player_packs(game, packs, false, true);
    script::call("guicallbacks.OnNewPlayerCreated");
    reset_players(lists, game.m_board);
}

void mount_player_packs(GameObject& game, file::PackManager& packs, bool lasting, bool for_making) {
    // Left out: the thread that asks for the packs is given another place among the others meanwhile (0x0015103C, 0x00151084).
    if (for_making && !game.m1801) {
        game.m1801 = true;
        packs.request(making_pack());
        packs.serve();
    }
    if (lasting && !game.m1802) {
        game.m1802 = true;
        packs.request(lasting_pack());
        packs.serve();
    }
}

void unmount_player_packs(GameObject& game, file::PackManager& packs, bool lasting, bool for_making) {
    if (for_making && game.m1801) {
        game.m1801 = false;
        packs.unmount(making_pack(), false);
    }
    if (lasting && game.m1802) {
        game.m1802 = false;
        packs.unmount(lasting_pack(), false);
    }
}

void mount_suits(file::PackManager& packs, bool fusion) {
    for (int i = 0; i < 4; ++i) packs.unmount(suit(!fusion, i), false);
    // For Fusion Mode the original asks for its first pack when the usual one of the same place isn't there, not when its own isn't.
    for (int i = 0; i < 4; ++i)
        if (!packs.is_mounted(suit(fusion && i > 0, i))) packs.request(suit(fusion, i));
    packs.serve();
}

void unmount_suits(file::PackManager& packs, bool fusion) {
    for (int i = 4; i-- > 0;) packs.unmount(suit(fusion, i), false);
}

void choose_difficulty(GameObject& game) {
    int32_t difficulty = 0;
    game.m_profile_board.get(StringId("SETTINGS").hash(), StringId("Difficulty"), &difficulty);
    game.m_fusion = game.m_fusion_is_forced || difficulty == 2;
    game.m_hard = game.m_hard_is_forced || difficulty == 1;
}

CEntity* make_samus(EntityLists& lists, ActorClasses& classes) {
    if (CEntity* const there = lists.m_first_player.get()) return there;
    CEntity* const made = make(lists, classes, kSamus, "Samus");
    if (made) mark_player(*made);
    lists.m_first_player = made;
    return made;
}

CEntity* make_ball(EntityLists& lists, ActorClasses& classes) {
    if (CEntity* const there = lists.m_second_player.get()) return there;
    CEntity* const made = make(lists, classes, kBall, kBall);
    if (made) {
        mark_player(*made);
        made->face({0, 0x1.921fb6p+0f, 0});   // to the right
        made->turn(false);
    }
    lists.m_second_player = made;
    return made;
}

CEntity* make_zero(EntityLists& lists, ActorClasses& classes) {
    if (CEntity* const there = lists.m_third_player.get()) return there;
    CEntity* const made = make(lists, classes, kZero, "samuszero");
    if (made) {
        made->m38 = 0;
        made->turn(false);
    }
    lists.m_third_player = made;
    return made;
}

// The class of the third goes one use down also when none was made of it.
void drop_players(EntityLists& lists, ActorClasses& classes) {
    if (CEntity* const third = lists.m_third_player.get()) drop(lists, *third);
    classes.let_go(StringId(kZero));
    for (const EntityHandle& player : {lists.m_second_player, lists.m_first_player})
        if (CEntity* const entity = player.get()) {
            CCharClass& of = *entity->actor_class;
            drop(lists, *entity);
            classes.let_go(of);
        }
}

void let_play(EntityLists& lists, CEntity* next) {
    static const StringId kMoved[] = {   // @ 0x00705314
        StringId("DAMAGE"), StringId("INVENTORY"), StringId("INPUT"), StringId("FACTION"), StringId("CALLBACKS"), StringId("LIFE"), StringId("SPECIALENERGY"),
        StringId("ABILITY"), StringId("FLEECHSWARMEFFECTS"), StringId("AUDIO"), StringId("PHASEDISPLACEMENT")};
    CEntity* const before = lists.m_player.get();
    if (before == next) return;
    if (before)
        for (CComponent* const part : before->parts) part->stops_playing(next);
    lists.m_player = next;
    if (!next) return;                       // FIX (A): with one before, the original goes on with null
    if (before) {
        for (const StringId& name : kMoved)
            // FIX (A): the original gives on a part that isn't there too.
            if (CComponent* const part = before->part(name)) next->add(before->take_out(*part));
        next->sort_parts();
        before->sort_parts();
        next->prepare_parts();
    }
    // Left out: which of its weapons the minimap's screen shows (0x001F452C).
    const CTunablePlayerMovement& slowed = CTunablePlayerMovement::s_tunable;
    set_slowed_time(next == lists.m_first_player.get() ? slowed.slow_down_factor : slowed.slow_down_factor_morph_ball);   // @ 0x001F9428
    for (CComponent* const part : next->parts) part->begins_to_play(before);
}

void reset_players(EntityLists& lists, Blackboard& kept) {
    CEntity *const first = lists.m_first_player.get(), *const playing = lists.m_player.get();
    for (CEntity* const one : {playing, first == playing ? lists.m_second_player.get() : first})
        if (one) {                           // @ 0x00175B9C
            if (auto* const items = dynamic_cast<CInventoryComponent*>(one->way(Way::kInventory))) items->read_section();
            for (CComponent* const part : one->parts) part->player_is_reset(kept);
        }
    see_what_suit_changes();
    script::call("guicallbacks.OnPlayerReinit");
}

void tell_player_of_level(EntityLists& lists) {
    CEntity* player = lists.m_player.get();
    if (!player) player = lists.m_first_player.get();
    if (!player) return;
    for (CComponent* const part : player->parts) part->level_changed();
}

}  // namespace msr::game
