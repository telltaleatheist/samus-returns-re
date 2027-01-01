#include "game/world/callbacks_component.h"

#include <cstring>
#include <iterator>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/camera/camera_around.h"
#include "game/camera/camera_component.h"
#include "game/camera/camera_presets.h"
#include "game/engine/fades.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/world/ability_component.h"
#include "game/world/ai_attack_component.h"
#include "game/world/aim_component.h"
#include "game/world/boss_ai.h"
#include "game/world/cutscene.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/dna_taking.h"
#include "game/world/drop_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/gamma_ai.h"
#include "game/world/grab_component.h"
#include "game/world/gun_component.h"
#include "game/world/input_component.h"
#include "game/world/interpolation_component.h"
#include "game/world/level_music.h"
#include "game/world/life_component.h"
#include "game/world/model_component.h"
#include "game/world/persistence_component.h"
#include "game/world/ridley_ai.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"
#include "game/world/smart_object.h"
#include "game/world/sound_there.h"
#include "game/world/sub_areas.h"
#include "game/world/surrounding_sounds.h"
#include "game/world/usable_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCallbacksComponent::s_class = a_class<CCallbacksComponent, CComponent>("CCallbacksComponent");

namespace {

// What both kinds of sound are told. FIX (A): the first four and "Stop On Change Anim" of kind 45 are 0 when they aren't said, where the
// original takes what its stack holds.
struct Told {
    explicit Told(NamedValues& given, bool stops_with_entity = false) : given(given) {
        asked.stops_with_entity = stops_with_entity;
        static const StringId kPitch("Pitch"), kPitchMost("PitchMax"), kNearest("Radius Min Attenuation"), kFarthest("Radius Max Attenuation"), kVolume("Volume"),
            kSound("Sound ID"), kFadeIn("Fade In Time"), kFadeOut("Fade Out Time"), kStopIn("Stop In Time"), kWithAction("Stop On Change Anim"),
            kWithEntity("Stop On Entity Dead");
        given.get_number(kPitch, &asked.pitch);
        given.get_number(kPitchMost, &most_pitch);
        given.get_number(kNearest, &asked.nearest);
        given.get_number(kFarthest, &asked.farthest);
        given.get_number(kVolume, &asked.volume);
        given.get(kSound.hash(), &sound);
        given.get_number(kFadeIn, &asked.fade_in);
        given.get_number(kFadeOut, &asked.fade_out);
        given.get_number(kStopIn, &stop_in);
        given.get(kWithAction.hash(), &asked.stops_with_action);
        given.get(kWithEntity.hash(), &asked.stops_with_entity);
    }
    // At a joint only with the type "C".
    void take_joint() {
        static const StringId kType("Type"), kNode("Node");
        String type, node;
        if (given.get(kType.hash(), &type) && type == "C") given.get(kNode.hash(), &node);
        asked.joint = StringId(node.c_str());
    }
    void take_group() {
        static const StringId kGroup("Sound Group Id");
        String group;
        asked.group = StringId(given.get(kGroup.hash(), &group) ? group.c_str() : "DEFAULT");
    }
    void draw_pitch() {
        const float part = canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f);
        asked.pitch = canonical(asked.pitch + canonical(part * canonical(most_pitch - asked.pitch)));
    }

    NamedValues& given;
    SoundAsked asked;
    String sound;
    float most_pitch = -1.0f, stop_in = -1.0f;
};

}  // namespace

namespace {

// FIX (A): the scene is passed over, which the original has no need to: what ends by itself isn't begun, as nobody sees what it is for.
bool is_unseen() { return g_cutscenes.plays() && g_cutscenes.take().m_is_unseen; }

float seconds_of(NamedValues& given) {
    static const StringId kTime("Time");
    float seconds = 0;
    given.get_number(kTime, &seconds);
    return seconds;
}

// @ 0x003DC6C4, 0x003DC990
void ignore_her_buttons(bool on) {
    const CEntity* const her = game_entities().m_player.get();
    if (auto* const input = her ? dynamic_cast<CInputComponent*>(her->way(Way::kInput)) : nullptr) input->ignore_all(on, false);
}

}  // namespace

// A file, or a piece by its name in the list. Left out: "IgnorePlayInViewerMode", for the makers' own viewer. @ 0x003589E8
void CCallbacksComponent::play_music_of_scene(NamedValues& given) {
    static const StringId kFile("Path (stream/xxx.wav)"), kVolume("Volume"), kLoop("Loop"), kFadeIn("Fade In Time");
    String name;
    sound::Piece piece;
    bool repeats = false;
    piece.volume = piece.fade_in = 1;
    given.get_number(kVolume, &piece.volume);
    given.get(kFile.hash(), &name);
    given.get(kLoop.hash(), &repeats);
    given.get_number(kFadeIn, &piece.fade_in);
    if (!*name.c_str() || (!repeats && is_unseen())) return;
    if (!std::strstr(name.c_str(), ".wav")) return play_music(name.c_str(), sound::kEvent, sound::kResumes, -1, piece.fade_in);
    if (!g_music) return;
    piece.file = StringId(name.c_str()), piece.repeats = repeats ? -1 : 0, piece.importance = sound::kEvent, piece.change = 1;
    g_music->play(0, piece, sound::kResumes);
}

// Which of up to eight files is drawn, even when there is one. The first of them only comes when no other is there: 0 gives the second as 1 does.
void CCallbacksComponent::play_one_of(NamedValues& given) {
    static const StringId kOthers[] = {StringId("Alternative Sound ID 1"), StringId("Alternative Sound ID 2"), StringId("Alternative Sound ID 3"), StringId("Alternative Sound ID 4"),
                                       StringId("Alternative Sound ID 5"), StringId("Alternative Sound ID 6"), StringId("Alternative Sound ID 7")};
    static const StringId kType("Sound Type");
    Told told(given);
    if (told.sound.length() <= 1) return;
    String others[std::size(kOthers)];
    int32_t count = 1;
    for (size_t i = 0; i < std::size(kOthers); ++i)
        if (given.get(kOthers[i].hash(), &others[i]) && others[i].length() > 1) ++count;
    const int32_t drawn = crt::random() % count;
    const String* chosen = &told.sound;
    for (size_t i = 0; i < std::size(kOthers) && chosen == &told.sound; ++i)
        if (others[i].length() > 1 && drawn <= int32_t(i) + 1) chosen = &others[i];
    if (told.most_pitch > told.asked.pitch) told.draw_pitch();
    if (*chosen == "[empty]") return;   // a file's word for no sound this time
    told.take_joint();
    told.take_group();
    told.asked.sound = StringId(chosen->c_str());
    given.get(kType.hash(), &told.asked.type);
    const float fade_out = told.asked.fade_out;
    told.asked.fade_out = 0;   // it is only for the stop
    ask(told.asked, told.stop_in, fade_out);
}

// "Managed" (0x003586E8) is left out: it is read and passed on to 0x005929B8, which doesn't look at it.
void CCallbacksComponent::play_sound(NamedValues& given) {
    Told told(given, true);
    if (told.most_pitch >= told.asked.pitch) told.draw_pitch();
    told.take_joint();
    told.take_group();
    told.asked.sound = StringId(told.sound.c_str());
    told.asked.loops = true;
    ask(told.asked, told.stop_in, told.asked.fade_out);
}

// @ 0x00593220, 0x005929B8, then 0x005933E0
void CCallbacksComponent::ask(const SoundAsked& asked, float stop_in, float fade_out) {
    auto* const sounds = dynamic_cast<EntitySounds*>(entity->way(Way::kAudio));
    const uint32_t which = sounds ? sounds->play(asked) : 0;
    if (which && stop_in >= 0.0f) sounds->stop_later(which, fade_out, stop_in);
}

// How the dead go: the action of their death says when. FIX (A): at once when no time is said, where the original takes what its stack holds.
void CCallbacksComponent::goes_in(NamedValues& given) {
    static const uint32_t kTime = name_hash("Time To Delete");
    float seconds = 0;
    given.get(kTime, &seconds);
    if (seconds == 0) game_entities().delete_later(*entity);
    else if (entity->seconds_left < 0) entity->seconds_left = seconds;   // 0x00593180
}

// The picture goes to a color (56), or comes back from it (57). FIX (A): what isn't said is 0, where the original takes what its stack holds.
void CCallbacksComponent::fades(int16_t kind, NamedValues& given) {
    static const StringId kTime("Time"), kColor[] = {StringId("R"), StringId("G"), StringId("B")};
    float seconds = 0, color[3] = {};
    given.get_number(kTime, &seconds);
    for (int i = 0; i < 3; ++i) given.get_number(kColor[i], &color[i]);
    ScreenFade& fade = g_game->m_first_fade;
    if (kind == 56) fade.fade_out(seconds, 0.25f, color, true);
    else fade.fade_in(0.1f, seconds, 0.25f, color);
}

// An actor of the take that plays is seen (80) or not (81), by a part of its name; without one the entity itself. The animations of its materials begin again when it says so.
void CCallbacksComponent::shows(bool seen, NamedValues& given) {
    static const StringId kLike("Actor Name Like"), kAgain("Reset Material Animation");
    String like;
    bool again = false;
    given.get(kLike.hash(), &like);
    given.get(kAgain.hash(), &again);
    if (like.length() > 0) return g_cutscenes.show_actor(like, seen, again);
    entity->show(seen);
    if (again) animate_materials_again(*entity);
}

void CCallbacksComponent::happened(int16_t kind, NamedValues* arguments, CAnimatedNode&) {
    if (uint16_t(kind) >= 0xF9) return;
    switch (kind) {   // the table at 0x00357878
        case 0:
            if (!cutscene_holds_fades() && !is_unseen()) play_one_of(*arguments);
            return;
        case 1: case 12: case 13:   // 0x00357C80
            if (CScriptComponent* const its = script_of(*entity)) its->happened(kind, *arguments);
            return;
        case 45:
            if (!cutscene_holds_fades() && !is_unseen()) play_sound(*arguments);
            return;
        case 55: {   // 0x0035875C
            static const StringId kSound("Sound ID"), kFadeOut("Fade Out Time"), kStopIn("Stop In Time");
            String sound;
            float fade_out = 0, stop_in = 0;
            arguments->get(kSound.hash(), &sound);
            arguments->get_number(kFadeOut, &fade_out);
            arguments->get_number(kStopIn, &stop_in);
            if (auto* const its = dynamic_cast<EntitySounds*>(entity->way(Way::kAudio))) its->stop(StringId(sound.c_str()), fade_out, stop_in);   // FIX (A): the original reads through null
            return;
        }
        case 64: {   // 0x0035A604, the ball in the Queen's last scene
            static const StringId kBoss("Boss"), kByBomb("QueenDeadByBomb");
            bool by_bomb = false;
            g_game->m_volatile_board.get(kBoss.hash(), kByBomb, &by_bomb);
            if (!by_bomb) entity->show(false);
            return;
        }
        case 67: play_music_of_scene(*arguments); return;
        case 68: stop_music(sound::kAllMusic, sound::kThenNext, 0); return;   // 0x00358C60
        case 82: stop_music(sound::kAllMusic, sound::kThenNext, seconds_of(*arguments)); return;   // 0x00358D90
        case 244: end_surrounding_streams(seconds_of(*arguments)); return;   // 0x00358D54
        case 245: {   // 0x0035A188, among the surroundings
            static const StringId kFile("Path (stream/xxx.wav)"), kVolume("Volume"), kLoop("Loop"), kFadeIn("Fade In Time");
            String file;
            float volume = 1, fade_in = 0;
            bool repeats = true;
            arguments->get(kFile.hash(), &file);
            arguments->get_number(kVolume, &volume);
            arguments->get(kLoop.hash(), &repeats);
            arguments->get_number(kFadeIn, &fade_in);
            if (repeats || !is_unseen()) begin_surrounding_stream(StringId(file.c_str()), volume, fade_in, repeats);
            return;
        }
        case 47: {   // 0x00357E5C
            static const StringId kAction("InputAction"), kFunction("Lua Callback");
            int32_t action = 0;
            String function;
            arguments->get(kAction.hash(), &action);
            arguments->get(kFunction.hash(), &function);
            if (!g_cutscenes.is_skipping()) g_cutscenes.wait_for(PlayerAction(uint16_t(1u << (action & 0xFF))), function);
            return;
        }
        case 56: case 57: fades(kind, *arguments); return;   // 0x00358804, 0x00358894
        case 60: goes_in(*arguments); return;
        case 77: case 78: case 85: case 162: case 163: case 224:   // 0x003587F0
            if (CComponent* const model = entity->way(Way::kModelUpdater)) static_cast<CModelUpdaterComponent*>(model)->happened(kind, *arguments);
            return;
        case 49: case 54: case 62: case 74: case 84: case 86: case 114: case 115: case 116: case 120: case 121: case 127: case 128: case 129: case 130: case 131: case 132:
        case 192: case 228: case 231:   // 0x00357DBC
            if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX))) effects->happened(kind, *arguments);
            return;
        case 3: case 111: case 179:   // 0x00359EBC
            if (auto* const aim = dynamic_cast<CAimComponent*>(entity->way(Way::kAim))) aim->happened(kind, arguments);
            return;
        case 21: case 22:
            if (CInterpolationComponent* const seen = interpolation_of(*entity)) seen->happened(kind, *arguments);
            return;
        case 43: case 138:   // 0x0035A92C
            if (CADNScannerUserComponent* const takes = dna_taking_of(*entity)) takes->happened(kind);
            return;
        case 35:   // 0x00357DE4
            if (CLifeComponent* const life = life_of(*entity)) life->happened(kind, arguments);
            return;
        case 29: case 87: case 241: case 248:   // 0x00357DF8
            if (CDropComponent* const drops = drop_of(*entity)) drops->happened(kind, arguments);
            return;
        case 2: case 6: case 7: case 8: case 11: case 16: case 17: case 23: case 24: case 25: case 27: case 32: case 34: case 44: case 58: case 61: case 69: case 70: case 73: case 83: case 92: case 94: case 98: case 99: case 119: case 122: case 123: case 141: case 146: case 157: case 158: case 174: case 176: case 177: case 181: case 189: case 190: case 191: case 193: case 225: case 243:   // 0x00357DA8
            if (auto* const ai = dynamic_cast<CAIComponent*>(entity->way(Way::kAI))) ai->happened(kind, arguments);
            return;
        case 152: {   // 0x003591B4
            static const StringId kItem("Item Name"), kHide("Hide Item"), kAgain("Reset Material Animation");
            String item;
            bool out = true, again = true;
            arguments->get(kItem.hash(), &item);
            arguments->get(kHide.hash(), &out);
            arguments->get(kAgain.hash(), &again);
            leave_out_scenery(StringId(item.c_str()), out, again);
            return;
        }
        case 153: {   // 0x00359804
            static const StringId kPreset("Preset"), kWay[] = {StringId("DirX"), StringId("DirY"), StringId("DirZ")};
            String preset;
            Vector3 way{0, 0, 0};
            arguments->get(kPreset.hash(), &preset);
            if (!*preset.c_str()) return;
            arguments->get_number(kWay[0], &way.x);
            arguments->get_number(kWay[1], &way.y);
            arguments->get_number(kWay[2], &way.z);
            shake_camera(StringId(preset.c_str()), way);
            return;
        }
        case 167: {   // 0x003598BC
            static const StringId kPreset("Preset");
            String preset;
            arguments->get(kPreset.hash(), &preset);
            if (*preset.c_str()) stop_shaking_camera(StringId(preset.c_str()));
            return;
        }
        case 187: case 188: {   // 0x00359CA4, 0x00359CE8. FIX (A): what isn't said is 0, where the original takes what its stack holds
            static const StringId kValue("Value");
            CCameraComponent* const camera = game_camera(game_entities());
            float nearest = 0;
            if (kind == 187) arguments->get_number(kValue, &nearest);
            if (camera && kind == 187) camera->see_from(nearest);
            else if (camera) camera->m_nearest = camera->m_kept_nearest;
            return;
        }
        case 156: {   // 0x0035A2C8
            static const StringId kPersistence("PERSISTENCE");
            if (CComponent* const its = entity->part(kPersistence); its && is_a(*its, &CPersistenceComponent::s_class)) static_cast<CPersistenceComponent*>(its)->happened(kind);
            return;
        }
        case 28: case 38:   // 0x00359E80
            if (CAbilityComponent* const its = abilities_of(*entity)) its->happened(kind, *arguments);
            return;
        case 117: play_camera_around(*entity, *arguments); return;
        case 100: {   // 0x00359094, the first of the Diggernaut's last stuns. She hears no buttons until the camera's file is over
            const auto* const ai = dynamic_cast<const CManicMinerBotAIComponent*>(entity->way(Way::kAI));
            if (ai && ai->m_last_stuns == 1) play_camera_around(*entity, *arguments, false, {[] { ignore_her_buttons(true); }, [] { ignore_her_buttons(false); }});
            return;
        }
        case 214: {   // 0x00358F44, a Gamma holds her: by a wall another file
            constexpr float kNear = 200;
            auto* const ai = dynamic_cast<CGammaAIComponent*>(entity->way(Way::kAI));
            float off = 0;
            const bool corner = ai && ai->climb({entity->place.angles().y < 0 ? -1.0f : 1.0f, 0, 0}, &off) == CGammaAIComponent::Climb::kNotYetAtWall && off < kNear;
            play_camera_around(*entity, *arguments, corner);
            return;
        }
        case 124: entity->turn(false); return;   // 0x003597EC, what flew by is gone
        case 93: {   // 0x0035A248. FIX (A): what isn't said is no, where the original takes what its stack holds
            static const StringId kShot("Shot");
            bool fires = false;
            arguments->get(kShot.hash(), &fires);
            if (auto* const gun = dynamic_cast<CGunComponent*>(entity->way(Way::kGun))) gun->end_charge_by_action(fires);
            return;
        }
        case 142: case 148:   // 0x00357C94
            if (auto* const attack = dynamic_cast<CAIAttackComponent*>(entity->way(Way::kAttack))) attack->happened(kind);
            return;
        case 20: case 66: case 147:   // 0x00357DD0. Of 204 to 213 and 215 to 217, which come there too, no action of the actor files has one
            if (CAnimationComponent* const its = animation_of(*entity)) its->happened(kind, *arguments);
            return;
        case 182:   // 0x00357CA8, and 161 and 169 below
            if (auto* const samus = dynamic_cast<CSamusMovement*>(entity->way(Way::kMovement))) samus->lower_gun();
            return;
        case 76:
            if (auto* const samus = dynamic_cast<CSamusMovement*>(entity->way(Way::kMovement))) samus->hold_side(*arguments);
            return;
        case 89: {   // 0x00357CBC, of the thing that is used, or of the player
            static const StringId kUsable("USABLE"), kSmartObject("SMARTOBJECT");
            if (CComponent* const usable = entity->part(kUsable); usable && is_a(*usable, &CUsableComponent::s_class)) return static_cast<CUsableComponent*>(usable)->ride_begins();
            if (CComponent* const object = entity->part(kSmartObject); object && is_a(*object, &CSmartObjectComponent::s_class)) return static_cast<CSmartObjectComponent*>(object)->ride_begins();
        }
            [[fallthrough]];
        case 33: case 37:
            if (auto* const player = dynamic_cast<CPlayerMovement*>(entity->way(Way::kMovement))) player->happened(kind);
            return;
        case 42:
            if (auto* const samus = dynamic_cast<CSamusMovement*>(entity->way(Way::kMovement))) samus->pull_event(*arguments);
            return;
        case 151:   // 0x00359150
            if (CCameraComponent* const camera = game_camera(game_entities())) camera->stop_file();
            return;
        case 140: {   // 0x0035A700
            static const StringId kGone("Factor"), kSeconds("InterpTime");
            float gone = -1.0f, seconds = 0;
            arguments->get_number(kGone, &gone);
            arguments->get_number(kSeconds, &seconds);
            if (CBossAIComponent* const boss = last_boss()) boss->color_as_own(*entity, gone, seconds);
            return;
        }
        case 165:   // 0x0035A684
            if (const CRidleyAIComponent* const ai = ridley()) ai->color_as_own(*entity);
            return;
        case 95:   // 0x00357CA8
            if (auto* const moves = dynamic_cast<CEnemyMovement*>(entity->way(Way::kMovement))) moves->happened(kind, *arguments);
            return;
        case 4: case 19: case 161: case 169:
            if (auto* const samus = dynamic_cast<CSamusMovement*>(entity->way(Way::kMovement))) samus->happened(kind);
            return;
        case 234: {   // 0x00359328, with a text; one that has "true" in it is a yes
            static const StringId kFunction("LUA Function"), kFirst("Param1");
            String function, first;
            arguments->get(kFunction.hash(), &function);
            arguments->get(kFirst.hash(), &first);
            if (std::strstr(first.c_str(), "true")) script::call(function.c_str(), {true});
            else script::call(function.c_str(), {first.c_str()});
            return;
        }
        case 235: {   // 0x003593F4, with two texts, of which each is a yes if it has "true" in it
            static const StringId kFunction("LUA Function"), kFirst("Param1"), kSecond("Param2");
            String function, first, second;
            arguments->get(kFunction.hash(), &function);
            arguments->get(kFirst.hash(), &first);
            arguments->get(kSecond.hash(), &second);
            script::call(function.c_str(), {std::strstr(first.c_str(), "true") != nullptr, std::strstr(second.c_str(), "true") != nullptr});
            return;
        }
        case 79: {   // 0x003592F0
            static const StringId kFunction("LUA Function");
            String function;
            if (arguments->get(kFunction.hash(), &function)) script::call(function.c_str());   // FIX (A): the original calls through null without a name
            return;
        }
        case 80: case 81: shows(kind == 80, *arguments); return;   // 0x00359504, 0x00359648
        case 232: {   // 0x00359EE4. FIX (A): without a state the original takes whatever its stack held
            static const StringId kState("State"), kLock("LockState");
            int32_t state = 0;
            bool keeps = false;
            arguments->get(kState.hash(), &state);
            arguments->get(kLock.hash(), &keeps);
            keep_music(false);
            ask_for_music(sound::MusicState(uint32_t(state) + 1));
            keep_music(keeps);
            return;
        }
        case 233: {   // 0x0035A030. Left out: the same for the look, "Environment"
            static const StringId kMusic("Music"), kSound("Sound");
            bool music = false, sounds = false;
            arguments->get(kMusic.hash(), &music);
            arguments->get(kSound.hash(), &sounds);
            hold_surrounding_sounds(sounds);
            hold_level_music(music);
            return;
        }
        case 236: end_music_stream(); return;   // 0x0035A0C4
        case 237: begin_surrounding_sound_again(); return;   // 0x0035A148
        case 238:   // 0x0035A304, the surroundings are the sub-area's again
            if (g_sub_areas && g_sub_areas->now()) choose_look(look_of_sub_area(), true, false);
            return;
        case 239: {   // 0x0035A3D8, a look that the level has for a scene
            static const StringId kLook("Preset");
            String look;
            arguments->get(kLook.hash(), &look);
            choose_look(StringId(look.c_str()), true, false);
            return;
        }
        case 242: {   // 0x003594D0
            static const StringId kLines("LUA Function");
            String lines;
            if (arguments->get(kLines.hash(), &lines)) script::run_text(lines.c_str());   // FIX (A): the original goes on with null
            return;
        }
        case 246: {   // 0x0035924C, a light or a model of the level
            static const StringId kName("Item Name"), kOn("Enable");
            String name;
            bool on = true;
            arguments->get(kName.hash(), &name);
            arguments->get(kOn.hash(), &on);
            turn_level_thing(StringId(name.c_str()), on);
            return;
        }
        case 247: {   // 0x0035A7E4, a light of the level that is as strong as a color of the entity's own model is opaque
            static const StringId kLight("Light"), kMaterial("Material"), kColor("Constant");
            String light, material;
            int32_t color = 0;
            arguments->get(kMaterial.hash(), &material);
            arguments->get(kLight.hash(), &light);
            arguments->get(kColor.hash(), &color);
            CComponent* const its = entity->way(Way::kModelUpdater);
            const DrawnModel* const drawn = its && *material.c_str() ? its->drawn_model() : nullptr;
            have_light_follow(StringId(light.c_str()), drawn ? drawn->model() : nullptr, StringId(material.c_str()), uint32_t(color));
            return;
        }
        case 88:   // 0x003587DC
            if (CGrabComponent* const holds = grab_of(*entity)) holds->happened(kind, *arguments);
            return;
        case 240: {   // 0x0035A44C, of a sub-area by its name, or of the one that she is in
            static const StringId kArea("SubArea"), kSetup("Setup"), kKept("Persistent");
            String area, setup;
            bool kept = false;
            arguments->get(kSetup.hash(), &setup);
            arguments->get(kArea.hash(), &area);
            arguments->get(kKept.hash(), &kept);
            if (!g_sub_areas) return;
            const bool is_hers = std::strcmp(area.c_str(), "Current") == 0;
            const SubAreaState* const now = g_sub_areas->now();
            g_sub_areas->change_setup(is_hers ? now && now->m_area ? now->m_area->m_name : StringId() : StringId(area.c_str()), StringId(setup.c_str()), kept, false);
            return;
        }
        case 229: {   // 0x00358924. FIX (A): a speed or time that isn't said is 1 and 0, where the original takes what its stack holds
            static const StringId kSpeed("Slomo"), kCurve("Function");
            float speed = 1;
            String curve;
            arguments->get_number(kSpeed, &speed);
            arguments->get(kCurve.hash(), &curve);
            g_game->ease_speed_for(speed, seconds_of(*arguments), StringId(curve.c_str()));
            return;
        }
        // Nothing in the original either.
        case 26: case 36: case 39: case 41: case 46: case 52: case 53: case 63: case 65: case 75: case 97: case 102: case 103: case 104: case 105:
        case 107: case 110: case 125: case 126: case 133: case 134: case 135: case 136: case 139: case 143: case 144: case 145: case 149: case 150:
        case 159: case 160: case 166: case 168: case 194: case 195: case 196: case 198: case 200: case 201: case 202: case 211: case 226: case 227:
            return;
        default: log_once("What an action sets off with number " + std::to_string(kind) + " isn't ported");
    }
}

}  // namespace msr::game
