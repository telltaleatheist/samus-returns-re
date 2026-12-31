// Our actor files on the requests of tests/world/actor_files.py, which has the original's side. stdin: a command to a line; stdout:
// what each answers, then what is read, all of it.
#include <bit>
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "game/file/pack_manager.h"
#include "game/world/ability_component.h"
#include "game/world/actor_class_parts.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/arachnus.h"
#include "game/world/arachnus_shots.h"
#include "game/world/arachnus_ball.h"
#include "game/world/attack_component.h"
#include "game/world/autoad_ai.h"
#include "game/world/autrack_ai.h"
#include "game/world/baby_ai.h"
#include "game/world/halzyn_ai.h"
#include "game/world/ramulken_ai.h"
#include "game/world/continuous_drool.h"
#include "game/world/dna_seal.h"
#include "game/world/door_shield_life.h"
#include "game/world/aim_component.h"
#include "game/world/drivel_stronger.h"
#include "game/world/drop_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement_settings.h"
#include "game/world/gawron_ai.h"
#include "game/world/grapple_beam.h"
#include "game/world/grapple_point.h"
#include "game/world/frozen_component.h"
#include "game/world/grab_component.h"
#include "game/world/electric_mine_movement.h"
#include "game/world/bee_swarm.h"
#include "game/world/blob_thrower_ai.h"
#include "game/world/blocking_plant_ai.h"
#include "game/world/billboard_component.h"
#include "game/world/bomb_fan.h"
#include "game/world/dummy_movement.h"
#include "game/world/fleech_swarm.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_movement.h"
#include "game/world/glowfly_ai.h"
#include "game/world/glowfly_parts.h"
#include "game/world/gravitt_ai.h"
#include "game/world/gunzoo.h"
#include "game/world/scene_model_animation.h"
#include "game/world/swarm_attack.h"
#include "game/world/swarm_controller.h"
#include "game/world/tsumuri_ai.h"
#include "game/world/tsumuri_trail.h"
#include "game/world/hornoad_ai.h"
#include "game/world/item_life.h"
#include "game/world/moto_ai.h"
#include "game/world/movement.h"
#include "game/world/projectile_movement.h"
#include "game/world/persistence_component.h"
#include "game/world/elevator_component.h"
#include "game/world/save_station_component.h"
#include "game/world/ship_recharge_component.h"
#include "game/world/wallfire_ai.h"
#include "game/world/wallfire_ball_ai.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/queen_ai.h"
#include "game/world/ridley_ai.h"
#include "game/world/queen_plasma_balls.h"
#include "game/world/diggernaut_rock.h"
#include "game/world/diggernaut_lasers.h"
#include "game/world/omega_ai.h"
#include "game/world/zeta_ai.h"
#include "game/world/zeta_fire.h"

#include "printing_cartridge.h"

using namespace msr;
using namespace msr::game;

namespace {

unsigned bits(float value) { return std::bit_cast<uint32_t>(value); }

void show_bytes(const uint8_t* bytes, size_t count) {
    for (size_t i = 0; i < count; ++i) std::printf("%02x", bytes[i]);
}

void show_stream(const MemoryStream& stream) {
    MemoryStream copy;
    copy.write(stream);
    copy.move_to(0);
    std::vector<uint8_t> bytes(copy.size());
    copy.read(bytes.data(), copy.size());
    show_bytes(bytes.data(), bytes.size());
}

void show_one(const StringId& name) { std::printf(" %s", name.c_str()); }
void show_one(bool is) { std::printf(" %d", is); }
template <typename T>
void show_one(const T& value) { std::printf(" %08x", std::bit_cast<uint32_t>(value)); }

void show_part(const CCharClassComponent& part) {
    std::printf("part %s %s %08x %d %s", part.name.c_str(), part.component.c_str(), bits(part.interval), part.m14,
                dynamic_cast<const UnportedPart*>(&part) ? "" : part.get_class()->name);
    if (const auto* const p = dynamic_cast<const UnportedPart*>(&part)) show_bytes(p->kept.data(), p->kept.size());
    if (const auto* const p = dynamic_cast<const CCharClassModelUpdaterComponent*>(&part))
        for (const Vector3& v : {p->place_offset, p->angle_offset}) std::printf(" %08x %08x %08x", bits(v.x), bits(v.y), bits(v.z));
    if (const auto* const p = dynamic_cast<const CCharClassAnimationComponent*>(&part))
        for (const StringId& file : p->brings) std::printf(" %s", file.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassFXComponent*>(&part))
        for (const auto& effect : p->effects) std::printf(" %s,%d,%d", effect.name.c_str(), effect.m04, effect.kind);
    if (const auto* const p = dynamic_cast<const CCharClassSceneModelAnimationComponent*>(&part)) {
        std::printf(" %s", p->m_at_play.c_str());
        for (const auto& row : p->m_rows) std::printf(" %s,%s", row.m_model.c_str(), row.m_name.c_str());
    }
    if (const auto* const p = dynamic_cast<const CCharClassMovementComponent*>(&part)) std::printf(" %08x %08x", bits(p->motion_speed), bits(p->friction));
    if (const auto* const p = dynamic_cast<const CCharClassDummyMovement*>(&part)) std::printf(" %d", p->m_can_fall);
    if (const auto* const p = dynamic_cast<const CCharClassFleechSwarmMovement*>(&part)) std::printf(" %08x %08x", bits(p->m_top_speed), bits(p->m_speed_up));
    if (const auto* const p = dynamic_cast<const CCharClassBombFanComponent*>(&part)) std::printf(" %08x", bits(p->m_length));
    if (const auto* const p = dynamic_cast<const CCharClassAimComponent*>(&part))
        for (const float x : {p->auto_aim_width, p->auto_aim_length, p->auto_aim_cone_length, p->auto_aim_interp, p->lock_on_interp, p->lock_on_prediction, p->lock_after_dead,
                              p->keeps_front, p->laser_goes_after, p->analog_interp, p->front_after_shot, p->front_after_slant, p->front_after_second_gun})
            std::printf(" %08x", bits(x));
    if (const auto* const p = dynamic_cast<const CCharClassItemLifeComponent*>(&part))
        for (const float x : {p->m_power_beam, p->m_wave_beam, p->m_spazer_beam, p->m_plasma_beam, p->m_ice_beam, p->m_charge_beam, p->m_weapon_boost, p->m_missile, p->m_super_missile,
                              p->m_bomb, p->m_screw_attack, p->m_spin_attack})
            std::printf(" %08x", bits(x));
    if (const auto* const p = dynamic_cast<const CCharClassDoorShieldLifeComponent*>(&part)) std::printf(" %d %08x", p->m_by_material, bits(p->m_goes_after));
    if (const auto* const p = dynamic_cast<const CCharClassGrabComponent*>(&part)) {
        std::printf(" %s", p->m_camera_effect.c_str());
        for (const Grab& one : p->m_kinds) {
            std::printf(" %d %s %s %08x %d %d %d %d %d", int(one.m_leads), one.m_target_class.c_str(), one.m_action.c_str(), bits(one.m_seconds), one.m_level_with, one.m_not_by_melee, one.m_turns, one.m_ends_shots, one.m18);
            for (const Grab::Range* const range : {&one.m_begins, &one.m_holds}) {
                for (const float each : {range->m_least.x, range->m_least.y, range->m_least.z, range->m_most.x, range->m_most.y, range->m_most.z, range->m_most_above_ground, range->m_its_most_above_ground}) std::printf(" %08x", bits(each));
                std::printf(" %d %d", range->m_on_ground, range->m_its_on_ground);
            }
        }
    }
    if (const auto* const p = dynamic_cast<const CCharClassUsableComponent*>(&part)) {
        for (const String* const text : {&p->m_question, &p->m_can_not_use, &p->m_success}) std::printf(" '%s'", text->c_str());
        if (const auto* const ship = dynamic_cast<const CCharClassShipRechargeComponent*>(p)) std::printf(" '%s' '%s'", ship->m_save_success.c_str(), ship->m_save_question.c_str());
        for (const StringId* const name : {&p->m_prepare_left, &p->m_prepare_right, &p->m_use_begins, &p->m_usable_begins, &p->m_use, &p->m_usable, &p->m_use_leaves, &p->m_usable_leaves, &p->m_use_ends, &p->m_usable_ends, &p->m_use_idle})
            std::printf(" %s", name->c_str());
        std::printf(" %08x %08x", bits(p->m_grab_seconds), bits(p->m_use_seconds));
        if (const auto* const station = dynamic_cast<const CCharClassSaveStationUsableComponent*>(p)) std::printf(" %s", station->m_save_effect.c_str());
        if (const auto* const seal = dynamic_cast<const CCharClassMetroidDNAUsableComponent*>(p))
            for (const StringId* const name : {&seal->m_ends_with_all, &seal->m_all_camera, &seal->m_all_camera_id, &seal->m_end_camera, &seal->m_end_camera_id, &seal->m_checking, &seal->m_checking_camera, &seal->m_checking_camera_id, &seal->m_waits_after}) std::printf(" %s", name->c_str());
        if (const auto* const elevator = dynamic_cast<const CCharClassElevatorUsableComponent*>(p))
            for (const StringId* const name : {&elevator->m_usable_up, &elevator->m_usable_down, &elevator->m_usable_arrives_up, &elevator->m_usable_arrives_down}) std::printf(" %s", name->c_str());
    }
    if (const auto* const p = dynamic_cast<const CCharClassEnemyLifeComponent*>(&part)) {
        for (const float x : {p->m_power_beam, p->m_wave_beam, p->m_spazer_beam, p->m_plasma_beam, p->m_ice_beam, p->m_charge_beam, p->m_weapon_boost, p->m_missile, p->m_super_missile,
                              p->m_bomb, p->m_screw_attack, p->m_spin_attack})
            std::printf(" %08x", bits(x));
        std::printf(" %d %08x %08x %08x %d %d", p->m_dies_of_power_bombs, bits(p->m_flash_for), bits(p->m_least_between_sounds), bits(p->m_most_between_sounds), p->m_immune_effect,
                    p->m_never_turns);
    }
    if (const auto* const p = dynamic_cast<const CCharClassFrozenComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_absorbs_ice, p->m_goes_to_pieces, p->m_thaws_by_action, p->m_ice_model, p->m_charged_ice_model, p->m_ice_scale, p->m_keeps_damage, p->m_shakes_for, p->m_shakes_by, p->m_extra_material,
             p->m_extra_charged_color_r, p->m_extra_charged_color_g, p->m_extra_charged_color_b, p->m_extra_charged_color_a, p->m_extra_color_r, p->m_extra_color_g, p->m_extra_color_b, p->m_extra_color_a,
             p->m_extra_thaw_color_r, p->m_extra_thaw_color_g, p->m_extra_thaw_color_b, p->m_extra_thaw_color_a, p->m_extra_usual_color_r, p->m_extra_usual_color_g, p->m_extra_usual_color_b,
             p->m_extra_usual_color_a, p->m_extra_charged_color_acc1, p->m_extra_color_acc1, p->m_extra_thaw_color_acc1, p->m_extra_usual_color_acc1);
    }
    if (const auto* const p = dynamic_cast<const CCharClassDropComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_nothing, p->m_life, p->m_big_life, p->m_aeion, p->m_missile, p->m_super_missile, p->m_power_bomb, p->m_dna, p->m_spring_ball, p->m_aeion_factor_when_charging, p->m_least_aeion,
             p->m_most_aeion, p->m_least_big_aeion, p->m_most_big_aeion, p->m_count, p->m_least_boosted_aeion, p->m_most_boosted_aeion, p->m_least_boosted_big_aeion, p->m_most_boosted_big_aeion,
             p->m_least_distance, p->m_most_distance, p->m_depth, p->m_least_of_kind, p->m_most_of_kind, p->m_least_super_missiles, p->m_most_super_missiles, p->m_on_death, p->m_items_on_death,
             p->m_aeion_on_death, p->m_items_by_melee, p->m_aeion_by_melee, p->m_items_by_electric_melee, p->m_aeion_by_electric_melee, p->m_not_into_ground, p->m_joint);
        for (const Vector3& v : {p->m_offset, p->m_drop_offset}) show(v.x, v.y, v.z);
        std::printf(" %s", p->m_side.c_str()), show(p->m_only_that_side, p->m_taken_at_once);
    }
    if (const auto* const p = dynamic_cast<const CCharClassAbilityComponent*>(&part)) std::printf(" %d %s %s", p->m_locks_on, p->m_kill_effect.c_str(), p->m_kill_sound.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassWeaponMovement*>(&part))
        std::printf(" %s %s %08x %08x %08x %08x", p->m_damage_name.c_str(), p->m_source_names.c_str(), p->m_kinds, uint32_t(p->m_type), uint32_t(p->m_lightning), uint32_t(p->m_strength));
    if (const auto* const p = dynamic_cast<const CCharClassProjectileMovement*>(&part)) std::printf(" %s %d", p->m_camera_effect.c_str(), p->m_looks_before);
    if (const auto* const p = dynamic_cast<const CCharClassAlphaElectricMineMovement*>(&part)) show_one(p->m_blast_radius);
    if (const auto* const p = dynamic_cast<const CCharClassAlphaGiantElectricMineMovement*>(&part)) show_one(p->m_blast_radius);
    if (const auto* const p = dynamic_cast<const CCharClassDrivelStrongAcidBombMovement*>(&part)) std::printf(" %s %s", p->m_drool.c_str(), p->m_cloud.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassZetaFireBallMovement*>(&part)) std::printf(" %u", uint32_t(p->m_kind));
    if (const auto* const p = dynamic_cast<const CCharClassRidleyFireSweepBallMovement*>(&part)) std::printf(" %s", p->m_shock_wave_effect.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassManicMinerBotRockMovement*>(&part)) std::printf(" %s %08x", p->m_burst_effect.c_str(), bits(p->m_bursts_above));
    if (const auto* const p = dynamic_cast<const CCharClassArachnusFireSplash*>(&part))
        show_one(p->m_blast_radius), show_one(p->m_spreads), show_one(p->m_spreads_to), show_one(p->m_spreads_for), show_one(p->m_burns_for);
    if (const auto* const p = dynamic_cast<const CCharClassAINavigationComponent*>(&part))
        show_one(p->m_looks_up), show_one(p->m_full_look_up_at), show_one(p->m_most_look_up), show_one(p->m_reached_at), show_one(p->m_looks_ahead);
    if (const auto* const p = dynamic_cast<const CCharClassEnemyMovement*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->can_fall, p->initial_state, p->turn_180, p->idle, p->walking_relax, p->walking_front, p->walking_back, p->walking_front_begins, p->walking_back_begins,
             p->walking_front_ends, p->walking_back_ends, p->flying_relax, p->flying_front, p->flying_back, p->flying_up, p->flying_down, p->flying_blend, p->flying_up_from,
             p->flying_down_from, p->has_flying_turn_speed, p->flying_turn_speed, p->side_relax, p->side_walk, p->side_left, p->side_right, p->turns_as_it_moves,
             p->least_speed_to_turn, p->full_speed_to_turn, p->most_turn_y, p->usual_turn_y, p->most_turn_z, p->usual_turn_z, p->walk_up, p->walk_down, p->walk_up_blend,
             p->walk_down_blend, p->corner_from, p->corner_until, p->corner_by_distance, p->walk_up_goes_on, p->walk_down_goes_on, p->along_ground, p->on_two_legs,
             p->moves_when_frozen, p->collision_rounds, p->stops_in_last_round, p->only_its_scenery, p->ground_tolerance);
    }
    if (const auto* const p = dynamic_cast<const CCharClassGlowflyMovementComponent*>(&part)) std::printf(" %s", p->runs.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassGammaMovement*>(&part))
        for (const StringId* const name : {&p->frozen_relax, &p->frozen_front, &p->frozen_back, &p->frozen_front_begins, &p->frozen_back_begins, &p->frozen_front_ends, &p->frozen_back_ends}) show_one(*name);
    if (const auto* const p = dynamic_cast<const CCharClassAttackComponent*>(&part))
        std::printf(" %s %s %08x %d %d %d %d %d %s %s %s %s", p->m_damage.c_str(), p->source(), p->m_source.kinds, p->m_without_turn, p->m_turns_to_collider, p->m_without_reaction, p->m_always_reacts,
                    int(p->m_effect), p->m_down.c_str(), p->m_up.c_str(), p->m_front.c_str(), p->m_back.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassSwarmAttackComponent*>(&part)) std::printf(" %08x", bits(p->m_most_damage));
    if (const auto* const p = dynamic_cast<const CCharClassTsumuriAttackComponent*>(&part)) std::printf(" %08x %08x %s", bits(p->m_damage_every), bits(p->m_dies_after), p->m_cloud.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassGrappleBeamComponent*>(&part)) show_one(p->m_damage);
    if (const auto* const p = dynamic_cast<const CCharClassGrapplePointComponent*>(&part)) std::printf(" %u %d %s", static_cast<uint32_t>(p->m_kind), p->m_glows, p->m_drag_action.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassPersistenceComponent*>(&part)) std::printf(" %s %s %s %s", p->m_truth.c_str(), p->m_count.c_str(), p->m_number.c_str(), p->m_section.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassAIComponent*>(&part)) {
        const auto real = [](float x) { std::printf(" %08x", bits(x)); };
        const auto three = [&real](const Vector3& v) { real(v.x), real(v.y), real(v.z); };
        real(p->m_short_distance), real(p->m_long_distance);
        std::printf(" %d %d %s %s", p->m_sleeps_out_of_view, p->m_same_from_both_sides, p->m_life.c_str(), p->m_defeated_class.c_str());
        real(p->m_least_chase), real(p->m_most_chase);
        std::printf(" %d %08x %d %d %d", p->m_electric_area, bits(p->m_electric_area_most), p->m_uses_target_place, p->m_melee_height, p->m_melee_camera);
        real(p->m_melee_camera_z), real(p->m_melee_camera_for), real(p->m_counter_camera_z);
        std::printf(" %s %s %d %s %s", p->m_lock_node.c_str(), p->m_crazy_end_action.c_str(), int(p->m_electrified_reaction), p->m_electrified_end_action.c_str(), p->m_crazy_node.c_str());
        three(p->m_crazy_place), three(p->m_crazy_angles);
        std::printf(" %s", p->m_electrified_node.c_str());
        three(p->m_electrified_place), three(p->m_electrified_angles);
    }
    if (const auto* const p = dynamic_cast<const CCharClassBehaviorTreeAIComponent*>(&part)) std::printf(" %s", p->m_tree.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassGravittAIComponent*>(&part)) std::printf(" %08x", bits(p->m_attack_distance));
    if (const auto* const p = dynamic_cast<const CCharClassMotoAIComponent*>(&part)) std::printf(" %08x", bits(p->m_near_after_push));
    if (const auto* const p = dynamic_cast<const CCharClassMotoStrongerAIComponent*>(&part)) std::printf(" %08x", bits(p->m_near_after_push));
    if (const auto* const p = dynamic_cast<const CCharClassManicMinerBotLaserComponent*>(&part)) std::printf(" %s", p->m_camera_on_impact.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassQueenPlasmaBalls*>(&part)) std::printf(" %s", p->m_camera_on_impact.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassContinuousDroolComponent*>(&part)) std::printf(" %s %s %08x", p->m_effect.c_str(), p->m_actor.c_str(), bits(p->m_begins_anew_after));
    if (const auto* const p = dynamic_cast<const CCharClassBlockingPlantAIComponent*>(&part)) std::printf(" %08x", bits(p->m_deactivated_for));
    if (const auto* const p = dynamic_cast<const CCharClassWallfireFlameAIComponent*>(&part))
        std::printf(" %s %08x %08x %08x %08x %08x", p->m_bump_effect.c_str(), bits(p->m_between), bits(p->m_prepares_for), bits(p->m_lasts), bits(p->m_burns_after), bits(p->m_short));
    if (const auto* const p = dynamic_cast<const CCharClassWallfireAIComponent*>(&part))
        std::printf(" %08x %08x %08x %08x %s", bits(p->m_between), bits(p->m_prepares_for), bits(p->m_farthest), bits(p->m_speed), p->m_damage.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassGunzooAIComponent*>(&part)) {
        std::printf(" %s", p->m_bump_effect.c_str());
        for (const float each : {p->m_rail_length, p->m_prepares, p->m_cools, p->m_reach, p->m_goes, p->m_shoots, p->m_until_shot, p->m_until_turn}) std::printf(" %08x", bits(each));
    }
    if (const auto* const p = dynamic_cast<const CCharClassAutrackAIComponent*>(&part)) {
        std::printf(" %s", p->m_bump_effect.c_str());
        for (const float each : {p->m_turns, p->m_turns_slowed, p->m_charges_for, p->m_waits_unseen, p->m_waits_off_screen, p->m_until_charging, p->m_shot_shows, p->m_shot_damage}) std::printf(" %08x", bits(each));
        std::printf(" %s", p->m_damage.c_str());
    }
    if (const auto* const p = dynamic_cast<const CCharClassRamulkenAIComponent*>(&part))
        for (const uint32_t each : {bits(p->m_goes), bits(p->m_goes_last), bits(p->m_after_thrown), bits(p->m_near_after_thrown), bits(p->m_reached_behind), uint32_t(p->m_rushes), bits(p->m_least_before_turn), bits(p->m_past_before_turn)}) std::printf(" %08x", each);
    if (const auto* const p = dynamic_cast<const CCharClassDrivelStrongerAIComponent*>(&part))
        for (const uint32_t each : {uint32_t(p->m_most_drools), bits(p->m_least_between), bits(p->m_most_between), bits(p->m_turn_distance)}) std::printf(" %08x", each);
    if (const auto* const p = dynamic_cast<const CCharClassHalzynAIComponent*>(&part))
        for (const float each : {p->m_farthest_stomp, p->m_reach, p->m_estimated, p->m_least_height}) std::printf(" %08x", bits(each));
    if (const auto* const p = dynamic_cast<const CCharClassGawronAIComponent*>(&part))
        for (const float each : {p->m_charging, p->m_until_charge, p->m_until_end, p->m_damage, p->m_radius, p->m_trail_length, p->m_trail_apart, p->m_trail_lasts, p->m_trail_goes_at}) std::printf(" %08x", bits(each));
    if (const auto* const p = dynamic_cast<const CCharClassBlobThrowerAIComponent*>(&part)) {
        std::printf(" %s %08x %08x", p->m_swarm.c_str(), bits(p->m_between_swarms), bits(p->m_comes_far));
        for (const Vector3& each : {p->m_left, p->m_right}) std::printf(" %08x %08x %08x", bits(each.x), bits(each.y), bits(each.z));
    }
    if (const auto* const p = dynamic_cast<const CCharClassAutoadAIComponent*>(&part)) {
        for (const float each : {p->m_detection_radius, p->m_damage_radius, p->m_expands_for, p->m_stays_for, p->m_reaction_radius}) std::printf(" %08x", bits(each));
        for (const String* const each : {&p->m_damage, &p->m_aeion, &p->m_disables}) std::printf(" %s", each->c_str());
    }
    if (const auto* const p = dynamic_cast<const CCharClassGlowflyAIComponent*>(&part)) {
        for (const float each : {p->m_burst_radius, p->m_sight_x, p->m_sight_y, p->m_bursts_within, p->m_unseen_most, p->m_unreached_most, p->m_seen_first}) std::printf(" %08x", bits(each));
        std::printf(" %s", p->m_damage.c_str());
    }
    if (const auto* const p = dynamic_cast<const CCharClassTsumuriAIComponent*>(&part))
        for (const float each : {p->m_trail_length, p->m_trail_between, p->m_trail_lasts, p->m_trail_goes_at, p->m_sight_x, p->m_sight_y}) std::printf(" %08x", bits(each));
    if (const auto* const p = dynamic_cast<const CCharClassGammaAIComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_is_evolved, p->m_frozen_for, p->m_frozen_unreached_for, p->m_least_until_landing, p->m_most_until_landing, p->m_least_until_takeoff, p->m_most_until_takeoff,
             p->m_least_more_until_takeoff, p->m_most_more_until_takeoff, p->m_least_until_flight, p->m_most_until_flight, p->m_flees_of_damage, p->m_flees_most, p->m_flees_least_climbs,
             p->m_flees_most_climbs, p->m_thaws_for, p->m_thaws_for_fleeing, p->m_thaws_for_held, p->m_thaws_on_ground_chance, p->m_thaws_at_once_chance, p->m_least_pause_flying,
             p->m_most_pause_flying, p->m_least_pause, p->m_most_pause, p->m_discharges_flying_for, p->m_discharges_for, p->m_electrifies_for, p->m_ram_speed, p->m_ram_speeds_up,
             p->m_ram_crazy_for, p->m_ram_crazy_of_wall_for, p->m_climbs_up_from, p->m_climbs_down_from, p->m_stagger, p->m_death_impulse, p->m_valve_distance, p->m_valve_waits_for,
             p->m_fight_box.x, p->m_fight_box.y, p->m_fight_box.z, p->m_death_camera, p->m_air_death_camera, p->m_death_close_camera, p->m_core_protected_on_ground,
             p->m_core_protected_flying, p->m_hit_speed_chance, p->m_hit_speed, p->m_hit_speed_for, p->m_hit_speed_curve, p->m_discharge_cone, p->m_pulse_damage, p->m_pulse,
             p->m_plasma_effect, p->m_missile_plasma_effect, p->m_stagger_damage, p->m_stagger_pause);
        for (const DeathCameras* const cameras : {&p->m_death_cameras, &p->m_air_death_cameras}) {
            show(cameras->m_is_named, cameras->m_other_way, cameras->m_other_side, cameras->m_goes_for);
            for (const DeathCameras::Camera* const one : {&cameras->m_from_afar, &cameras->m_close}) show(one->m_frame, one->m_comes, one->m_factor, one->m_comes_for, one->m_file);
        }
    }
    if (const auto* const p = dynamic_cast<const CCharClassZetaAIComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_death_camera, p->m_death_close_camera, p->m_bouncing_fire_ball, p->m_fire_ball, p->m_fire_ball_arc, p->m_is_evolved);
        const DeathCameras& cameras = p->m_death_cameras;
        show(cameras.m_is_named, cameras.m_other_way, cameras.m_other_side, cameras.m_goes_for);
        for (const DeathCameras::Camera* const one : {&cameras.m_from_afar, &cameras.m_close}) show(one->m_frame, one->m_comes, one->m_factor, one->m_comes_for, one->m_file);
    }
    if (const auto* const p = dynamic_cast<const CCharClassOmegaAIComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_shell_recovers_after, p->m_shell_recovers_at, p->m_shell_life, p->m_death_camera, p->m_death_close_camera, p->m_stalactite, p->m_is_evolved);
        const DeathCameras& cameras = p->m_death_cameras;
        show(cameras.m_is_named, cameras.m_other_way, cameras.m_other_side, cameras.m_goes_for);
        for (const DeathCameras::Camera* const one : {&cameras.m_from_afar, &cameras.m_close}) show(one->m_frame, one->m_comes, one->m_factor, one->m_comes_for, one->m_file);
    }
    if (const auto* const p = dynamic_cast<const CCharClassManicMinerBotAIComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_bumped_effect, p->m_drill_wave_after, p->m_laser_rounds_1, p->m_laser_rounds_2, p->m_vortex_bomb_speed, p->m_rock_speed, p->m_rock_apart, p->m_rock_wave_every,
             p->m_rock_laser_speed, p->m_rock_laser_prepares, p->m_rock_laser_hurts, p->m_head_life_1, p->m_head_life_1_again, p->m_head_life_2, p->m_head_life_2_again, p->m_head_life_3,
             p->m_head_life_3_again, p->m_spins, p->m_spin_seconds, p->m_least_attacks_1, p->m_most_attacks_1, p->m_least_attacks_2, p->m_most_attacks_2, p->m_least_attacks_3,
             p->m_most_attacks_3, p->m_stunned_sound, p->m_lightning_sound_1, p->m_lightning_sound_2, p->m_head_turns_sound, p->m_death_camera, p->m_death_close_camera);
        const DeathCameras& cameras = p->m_death_cameras;
        show(cameras.m_is_named, cameras.m_other_way, cameras.m_other_side, cameras.m_goes_for);
        for (const DeathCameras::Camera* const one : {&cameras.m_from_afar, &cameras.m_close}) show(one->m_frame, one->m_comes, one->m_factor, one->m_comes_for, one->m_file);
    }
    if (const auto* const p = dynamic_cast<const CCharClassQueenAIComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_arc_lasts, p->m_arc_goes_at, p->m_time_to_fail, p->m_most_grappled, p->m_most_stun_damage, p->m_most_stunned, p->m_least_camera_ahead, p->m_most_camera_ahead, p->m_camera_speed,
             p->m_camera_speed_back, p->m_inside_damage_every, p->m_most_inside, p->m_life_stagger_value, p->m_life_stagger_factor, p->m_death_camera, p->m_death_close_camera);
        const DeathCameras& cameras = p->m_death_cameras;
        show(cameras.m_is_named, cameras.m_other_way, cameras.m_other_side, cameras.m_goes_for);
        for (const DeathCameras::Camera* const one : {&cameras.m_from_afar, &cameras.m_close}) show(one->m_frame, one->m_comes, one->m_factor, one->m_comes_for, one->m_file);
    }
    if (const auto* const p = dynamic_cast<const CCharClassRidleyAIComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_least_flying, p->m_most_flying, p->m_least_flying_high, p->m_most_flying_high, p->m_high_from, p->m_flies_at, p->m_least_flies_2, p->m_most_flies_2, p->m_least_walks_2,
             p->m_most_walks_2, p->m_least_flies_3, p->m_most_flies_3, p->m_least_walks_3, p->m_most_walks_3, p->m_walks_after_forced, p->m_forced_after, p->m_stage_2_from, p->m_stage_3_from,
             p->m_drained_first, p->m_drained_second, p->m_sweep_least_to_wall, p->m_sweep_stops_from_wall, p->m_sweep_goes_past, p->m_shock_wave_radius, p->m_fire_balls_air_speed,
             p->m_fire_balls_ground_speed, p->m_grab_stops_from_wall, p->m_grab_goes_past, p->m_sweep_forced_from, p->m_hurt_sound_1, p->m_hurt_sound_2, p->m_least_between_sounds,
             p->m_most_between_sounds);
        const DeathCameras& cameras = p->m_death_cameras;
        show(cameras.m_is_named, cameras.m_other_way, cameras.m_other_side, cameras.m_goes_for);
        for (const DeathCameras::Camera* const one : {&cameras.m_from_afar, &cameras.m_close}) show(one->m_frame, one->m_comes, one->m_factor, one->m_comes_for, one->m_file);
    }
    if (const auto* const p = dynamic_cast<const CCharClassBabyHatchlingAIComponent*>(&part)) show_one(p->m_beside), show_one(p->m_over);
    if (const auto* const p = dynamic_cast<const CCharClassArachnusBallAIComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_ram.m_wall, p->m_ram.m_wall_back, p->m_ram.m_far, p->m_ram.m_most_rams, p->m_other, p->m_brakes_from, p->m_to_feet, p->m_to_feet_turned, p->m_to_feet_hit, p->m_to_feet_hit_back, p->m_jump.m_jump,
             p->m_jump.m_most_jumps, p->m_jump.m_until_it_hurt, p->m_jump.m_makes_waves);
    }
    if (const auto* const p = dynamic_cast<const CCharClassArachnusAIComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_to_ball, p->m_attacks_to_ball, p->m_least_to_stomp, p->m_most_to_stomp, p->m_death_camera, p->m_death_close_camera);
        const auto place = [&show](const Vector3& at) { show(at.x, at.y, at.z); };
        show(p->m_wave.m_least, p->m_wave.m_actor), place(p->m_wave.m_offset);
        show(p->m_fire.m_least, p->m_fire.m_falls_by, p->m_fire.m_actor), place(p->m_fire.m_offset), show(p->m_fire.m_least_speed, p->m_stomp.m_least);
    }
    if (const auto* const p = dynamic_cast<const CCharClassBillboardComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_groups, p->m_group_radius, p->m_least, p->m_most, p->m_radius, p->m_texture, p->m_columns, p->m_rows, p->m_color.x, p->m_color.y, p->m_color.z, p->m_any_brightness, p->m_any_color.x,
             p->m_any_color.y, p->m_any_color.z, p->m_alpha, p->m_any_alpha, p->m_strip, p->m_movement, p->m_movement_factor, p->m_group_movement, p->m_group_movement_factor, p->m_turned, p->m_strips,
             p->m_movements, p->m_loop_of_many, p->m_many, p->m_loop_of_few, p->m_loop_near, p->m_loop_far, p->m_impact, p->m_impacts, p->m_impact_near, p->m_impact_far);
    }
    if (const auto* const p = dynamic_cast<const CCharClassSwarmControllerComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_speed, p->m_least_wait, p->m_any_wait, p->m_leaves, p->m_most_leaving, p->m_life, p->m_attack_offset, p->m_drops);
        for (const auto* const names : {&p->m_group_movements, &p->m_movements, &p->m_strips}) {
            std::printf(" %zu", names->size());
            for (const StringId& name : *names) show_one(name);
        }
    }
    if (const auto* const p = dynamic_cast<const CCharClassFlockingSwarmControllerComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_reach, int32_t(p->m_turns), p->m_turn_speed, p->m_cohesion, p->m_separation, p->m_separation_factor, p->m_to_target, p->m_containment, p->m_sharp_turns);
    }
    if (const auto* const p = dynamic_cast<const CCharClassBeeSwarmControllerComponent*>(&part)) {
        const auto show = [](const auto&... each) { (show_one(each), ...); };
        show(p->m_joined_within, p->m_attack_way, p->m_attacks_within, p->m_dives, p->m_between_attacks, p->m_apart, p->m_apart_attacking, p->m_joins_within, p->m_rises, p->m_prepares_for, p->m_attack_speed);
        show(p->m_attack_color.x, p->m_attack_color.y, p->m_attack_color.z, p->m_attack_alpha, p->m_color_comes_in, p->m_color_goes_in, p->m_most_attacking, p->m_first_attack_sound, p->m_last_attack_sound);
        show(p->m_attack_sound, p->m_prepares_sound);
    }
    if (const auto* const p = dynamic_cast<const CCharClassHornoadAIComponent*>(&part)) std::printf(" %08x %08x %08x", bits(p->m_short_jump), bits(p->m_medium_jump), bits(p->m_long_jump));
    if (const auto* const p = dynamic_cast<const CCharClassCollisionComponent*>(&part)) {
        const Vector3& v = p->size_added_at_spawn_point;
        std::printf(" %s %d %d %08x %08x %08x", p->shapes.c_str(), p->m44, p->m45, bits(v.x), bits(v.y), bits(v.z));
    }
    std::printf("\n");
    for (const PartCall& call : part.calls) {
        std::printf("call %s %d %d", call.name.c_str(), call.lasts, call.skipped);
        for (const NamedValues::Entry& entry : call.arguments->entries()) std::printf(" %08x%c%u", entry.id, entry.kind, entry.place);
        std::printf(" ");
        show_stream(call.arguments->values());
        std::printf(" %s %s %u %d %d ", call.call.part.c_str(), call.call.function.c_str(), call.start, call.call.from == &call, call.call.m30);
        show_stream(call.call.arguments);
        std::printf("\n");
    }
}

void show_values(const NamedValues& values) {
    for (const NamedValues::Entry& entry : values.entries()) std::printf(" %08x%c%u", entry.id, entry.kind, entry.place);
    std::printf(" ");
    show_stream(values.values());
}

void show_calls(const std::deque<ActionCall>& calls) {
    for (const ActionCall& call : calls) {
        std::printf("does %s %d", call.name.c_str(), call.whole);
        for (const auto& span : call.spans) {
            std::printf(" %d-%d", span.first, span.last);
            show_values(*span.arguments);
        }
        std::printf("\n");
    }
}

void show_action(const StringId& name, const Action& action, const ActionSet& set) {
    std::printf("action %s %s %s %s %d %d %d %u %08x %08x %08x %08x", name.c_str(), action.name.c_str(), action.m24.c_str(), action.actor.c_str(), action.set == &set, action.m04,
                action.m08, action.frames, bits(action.seconds), bits(action.m14), bits(action.m18), action.flags);
    for (auto* node = action.animations.first(); node; node = node->next) std::printf(" %s=%s,%d", node->key.c_str(), node->value.file.c_str(), (action.flags & 0x40) != 0);
    std::printf("\n");
    show_calls(action.calls);
    for (size_t frame = 0; frame < action.events.size(); ++frame)
        for (const ActionEvent& event : action.events[frame]) {
            std::printf("event %zu of %zu %u %d %d", frame, action.events.size(), event.frame, event.kind, event.m10);
            show_values(*event.arguments);
            std::printf("\n");
        }
    for (int which = 0; which < 3; ++which)
        for (const ActionNote& note : action.notes[which]) {
            std::printf("note %d %d", which, note.kind);
            show_values(*note.arguments);
            std::printf("\n");
        }
}

void show_group(const StringId& name, const ActionGroup& group) {
    std::printf("group %s %s\n", name.c_str(), group.name.c_str());
    show_calls(group.calls);
    for (auto* set = group.sets.first(); set; set = set->next) {
        std::printf("set %s %s %d\n", set->key.c_str(), set->value->name.c_str(), set->value->group == &group);
        for (auto* node = set->value->actions.first(); node; node = node->next) show_action(node->key, *node->value, *set->value);
    }
}

void show(const std::string& name, const CCharClass& one) {
    std::printf("actor %s %s %s %d", name.c_str(), one.name.c_str(), one.model.c_str(), one.users);
    std::printf(" %d %08x %08x %08x %08x %08x %08x %08x %08x %08x", one.mE4, bits(one.mE8), bits(one.mEC), bits(one.mF0), bits(one.scale), bits(one.mF8),
                bits(one.mFC.x), bits(one.mFC.y), bits(one.mFC.z), bits(one.m108));
    std::printf(" %d %d %d %d %d %d %d needs", one.stored, one.m110, one.is_stored, one.m115, one.m116, one.not_enemy, one.m_ai_goes_on);
    for (const StringId& needed : one.needs) std::printf(" %s", needed.c_str());
    std::printf(" and");
    for (const StringId& needed : one.m9C) std::printf(" %s", needed.c_str());
    std::printf("\n");
    for (const auto& part : one.parts) show_part(*part);
    for (auto* node = one.groups.first(); node; node = node->next) show_group(node->key, *node->value);
    std::printf("sounds");
    for (const StringId& sound : one.sounds) std::printf(" %s", sound.c_str());
    std::printf("\n");
}

}  // namespace

int main() {
    build_classes();
    Cartridge rom("rom:/"), save("data:/");
    std::unique_ptr<file::Files> files;
    std::unique_ptr<ActorClasses> actors;
    std::vector<std::string> names;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name, more;
        words >> what >> name >> more;
        const auto bytes = [&more] {
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < more.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(more.substr(i, 2), nullptr, 16)));
            return data;
        };
        if (what == "new") {
            actors.reset();
            files.reset();
            rom.files.clear();
            names.clear();
        } else if (what == "file") {
            rom.files[name] = {"whole", bytes()};
        } else if (what == "name") {
            names.push_back(name);
        } else if (what == "boot") {
            files = file::start_files(&rom, &save);
            actors = std::make_unique<ActorClasses>(files->devices);
            std::printf("table %d\n", files->table_read);
        } else if (what == "use") {
            const CCharClass* const used = actors->use(StringId(name.c_str()), more.c_str());
            std::printf("used %d\n", used != nullptr);
            for (const std::string& known : names.empty() ? std::vector{name} : names)
                if (const CCharClass* const one = actors->find(StringId(known.c_str())))
                    show(known, *one);
        } else if (what == "damaged") {
            const std::vector<uint8_t> data = bytes();
            const std::unique_ptr<uint8_t[]> exact(new uint8_t[data.size()]);   // a sanitizer sees a read past it
            std::copy(data.begin(), data.end(), exact.get());
            std::printf("read %d\n", CCharClass().read({exact.get(), data.size()}));
        }
    }
    return 0;
}
