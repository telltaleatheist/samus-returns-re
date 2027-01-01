// The game itself, without a window, with the first Metroid: Samus comes to where its introduction begins, which ours passes over, and it is there. Its script begins
// the fight with that: the door locks, it flies along the paths of its first preset, the camera holds the two in view, missiles take its life and it goes on to its other presets, and it hurts Samus as she touches it. It is told not to attack here, so that it stays on its paths. When she is put outside its
// place the fight is over, the door can be opened and it goes back to its idle path; when she comes back it begins again, and the Metroid has gained life meanwhile.
#include "alpha_in_play.h"
#include "game/world/callbacks_component.h"

namespace {

void at_step(uint32_t frame) {
    static uint32_t came = 0, away = 0;
    static Vector3 least{0, 0, 0}, most{0, 0, 0};
    static float energy = 0, taken = 0, nearest = 1e9f, farthest = 0;
    static uint32_t unseen = 0;
    GameObject& game = *g_game;
    if (frame == kAsk) {
        check(script::call("Init.InitGameBlackboard"), "the game's script fills the blackboard for a new game");
        game.ask_for_mode(String("INGAME"));
        game.ask_for_scenario(String("c10_samus"), String("s000_surface"), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
        game.m_skip_recovery_once = true;       // the game would restart first
    }
    CEntity* const samus = frame >= kPut ? game_entities().m_player.get() : nullptr;
    if (!samus) return;
    const Alpha it = alpha();
    if (frame == kPut) {
        g_renderer = &keeper;
        const CEntity* const place = thing("TG_Intro_Alpha");
        check(place && !it, "there is none before its introduction");
        if (place) samus->put_at(ground_under(*samus, place->place.place()));
    }
    if (!came) {
        if (it) came = frame, most = least = it.at(), it.ai->m_no_attacks = true;   // `alpha_rams` has its attack
        else if (frame == kPut + 200) check(false, "it comes with its introduction");
        return;
    }
    const uint32_t step = frame - came;
    if (step <= 960 && !it) return check(false, "it lives"), came = ~0u, void();
    if (step == 100) {
        const auto* const sounds = dynamic_cast<const EntitySounds*>(it.own->way(Way::kAudio));
        check(sounds && sounds->heard(StringId("actors/alpha/alpha_loop.wav")), "it is heard all the time, as its script says when it comes");
        const auto* const input = dynamic_cast<const CInputComponent*>(samus->way(Way::kInput));
        check(fight_is_on(it), "its introduction begins the fight: its door is locked, and the fight's camera has come");
        check(input && !input->is_input_ignored(), "its introduction is over, and she can be played");
        check(!it.ai->m_placeholder && it.ai->m_idle_paths.size() == 1 && it.ai->m_preset_paths.size() == 3 && it.ai->m_mine_paths.size() == 3, "its script has told it of its paths, to the last");
        const auto* const its = dynamic_cast<const CCharClassAlphaAIComponent*>(it.ai->own());
        check(its && its->m_type == CCharClassAlphaAIComponent::Type::kNewborn && it.life->life() == 700 && it.life->most() == 700, "it is a newborn with its life");
        most = least = it.at();
    }
    if (step > 100 && step <= 400) {
        const std::string path = path_of(it) ? path_of(it) : "";
        away += (path != "PATH_Alpha001_001" && path != "PATH_Alpha001_002") || !it.ai->m_is_inside || !fight_is_on(it);
        const Vector3 at = it.at();
        least = {std::min(least.x, at.x), std::min(least.y, at.y), 0}, most = {std::max(most.x, at.x), std::max(most.y, at.y), 0};
    }
    if (step == 400) {
        std::printf("  it flew from %.0f to %.0f across and %.0f to %.0f up; %u steps off its paths\n", double(least.x), double(most.x), double(least.y), double(most.y), away);
        check(away == 0 && most.x - least.x > 1000 && most.y - least.y > 100, "it flies along the paths of its first preset, within its place, and the fight goes on");
        check(it.ai->m_ground.m_collider.get() && it.ai->m_ground.m_contact.m_at.y < least.y && it.ai->m_path.lines() > 0, "it knows the ground under it and the path along that");
        stands_at(*samus, least.x, least.y);     // farther to the left the Metroid can be too far from her for the camera, which then keeps only her in view (0x002D3884)
    }
    if (step == 500) {
        const HitResult by_missile = shoot(it, kMissile, "core"), by_beam = shoot(it, kPowerBeam, "core");
        std::printf("  a missile gives %d, a beam %d, life %.0f\n", int(by_missile), int(by_beam), double(it.life->life()));
        check(by_beam == HitResult::kCannotBeHurt && by_missile == HitResult::kHurt && it.life->life() == 600 && it.ai->m_preset == 0, "a missile takes its life, a beam doesn't");
        energy = life_of(*samus)->life();
    }
    if (step > 400 && step < 500 && step % 12 == 0) save("alpha_" + std::to_string(step));
    if (step > 520 && step < 700 && !(taken > 0)) {
        if (step % 10 == 0) samus->put_at(it.at());
        taken = energy - life_of(*samus)->life();
        if (taken > 0) save("alpha_hurts"), std::printf("  its touch takes %.1f\n", double(taken));
    }
    if (step > 420 && step < 900 && fight_camera()) {
        const float away = fight_camera()->m_distance;
        nearest = std::min(nearest, away), farthest = std::max(farthest, away);
        unseen += it.own->is_out_of_view() || samus->is_out_of_view();
    }
    if (step == 700) {
        check(taken == 14, "it hurts her as she touches it");
        for (int i = 0; i < 2; ++i) shoot(it, kMissile, "core");
        check(it.life->life() == 400 && it.ai->m_preset == 1, "with less than two thirds of its life it goes on to its second preset");
        for (int i = 0; i < 2; ++i) shoot(it, kMissile, "core");
        check(it.life->life() == 200 && it.ai->m_preset == 2, "and with less than a third to its third");
    }
    if (step == 760) {
        std::printf("  the camera was from %.0f to %.0f away; %u steps in which one of the two wasn't in view\n", double(nearest), double(farthest), unseen);
        check(farthest - nearest > 300 && unseen == 0, "the camera goes away and comes back so that both stay in view");
        samus->put_at(ground_under(*samus, {thing("TG_Intro_Alpha")->place.place().x - 700, samus->place.place().y, samus->place.place().z}));
    }
    if (step == 860) {
        check(!it.ai->m_target_inside && fight_is_off(it), "outside its place the fight is over, and the door is no longer locked");
        check(path_of(it) && std::string(path_of(it)) == "PATH_Alpha001_Idle", "it flies along its idle path again");
        stands_at(*samus, least.x - 350, least.y);
    }
    if (step == 960) {
        std::printf("  it has %.1f of its life\n", double(it.life->life()));
        check(fight_is_on(it), "as she comes back it begins again");
        check(std::fabs(it.life->life() - 233.3f) < 0.5f && it.ai->m_preset == 1, "and it has gained 10 for each second that she was away, so it is at its second preset again");
    }
    keeper.told.clear();
}

}  // namespace

int main() { return play(1180, 24); }
