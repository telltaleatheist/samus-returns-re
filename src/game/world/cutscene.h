// The game's cutscenes. One that isn't in the list of those played is passed over at once, as the original does with one that the player skips, so that their scripts are called and the player can go on.
// docs/cutscenes.md
#pragma once
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

#include "game/base/handle.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/data/pack_files.h"
#include "game/input/button_layout.h"
#include "game/math/vector3.h"
#include "game/world/entity.h"

namespace msr::game {

struct KeptCameraAnimation;

// Someone of a cutscene's cast: made for it, in none of the lists. The original keeps them as long as the sub-area has the cutscene.
struct CastMember {
    explicit CastMember(CEntity* entity) : m_entity(entity) {}
    ~CastMember();
    CastMember(const CastMember&) = delete;
    CEntity* m_entity;
};

// An actor of a take.
struct TakeActor {
    static constexpr uint32_t k3dsSize = 0x38;

    std::shared_ptr<CastMember> m_plays;             // +0x00, of the cast; null while the take isn't to be played
    StringId m_who;                                  // ours alone: its name in the cast
    EntityHandle m_stands_for;                       // +0x04, the game's own that isn't there meanwhile
    StringId m_name;                                 // +0x08, of that one; empty: it stands for none
    StringId m_joint;                                // +0x0C, where that one is afterwards,
    StringId m_after;                                // +0x10, and what it does then
    StringId m_action;                               // +0x14, what the actor itself does
    int32_t m_after_frame = 0;                       // +0x18, of m_after, where that begins
    // +0x1C not kept, 12 bytes: how the one that it stands for is let go before the end; no take that is played says so
    int32_t m_from = 0;                              // +0x28, the frame from which it is seen, by its action's tag "Cutscene Actor"
    int32_t m_until = -1;                            // +0x2C, that after which it isn't any more; -1: it stays
    bool m_is_made = false;                          // +0x30, whom it stands for is made for the take
    bool m_other_is_seen = true;                     // +0x31, whom it stands for, afterwards; that tag may say no
    bool m_is_over = false;                          // +0x32
    bool m_ai_is_off = false;                        // +0x33, of whom it stands for
    bool m_movement_is_off = false;                  // +0x34
};

// A cutscene is one take or more, each a file (.bmscu) that names the next.
struct Take {
    static constexpr uint32_t k3dsSize = 0x20C;

    // False, and nothing changed, for what isn't such a file. A part of 0x001761BC.
    bool read(data::Bytes file);
    // Whether it is seen: ours has all of it, but for the sounds. One with a cast that isn't is run to its end unseen.
    bool is_played() const;
    bool has_cast() const { return !m_actors.empty() && m_actors.front().m_plays; }

    // The scene, in take_scene.cpp.
    void begin();                                    // @ 0x001BA3F4
    void step(float delta);                          // @ 0x001BAB74
    void end();                                      // @ 0x0013FFB4
    bool skip();                                     // whether it is over then. @ 0x0059CAC0
    void pass();                                     // ours alone: its cast comes, plays to the end at once and goes, and nothing is seen of it
    // The time played goes on in one that can't be skipped, but not while its main actor is in an action that repeats. 0x0059C40C, 0x0059CCC8
    bool counts_as_played() const;
    void show_actor(const String& like, bool seen, bool animates_again);  // the main one is looked at last. @ 0x0059C930
    // Where the scene is heard from, between the camera and what it looks at. Inline in 0x001BAB74
    Vector3 ear_between(const Vector3& from, const Vector3& to);

    std::vector<TakeActor> m_actors;                 // ours alone, in the file's order; the original has the main one apart, and the others in a chain
    // +0x00 not kept, 52 bytes: that chain, and its category
    StringId m_camera_file;                          // +0x34
    std::shared_ptr<KeptCameraAnimation> m_camera_animation;   // +0x38, held so that it is there as the take begins
    // +0x3C not kept, 20 bytes: the lights' file, which no take that is played has
    std::vector<StringId> m_turned_on;               // +0x50, things of the level that are there only while it plays, such as the lights of space
    // +0x5C not kept, 12 bytes: the rest of that list
    String m_next;                                   // +0x68
    // +0x7C not kept, 40 bytes: two texts, which one take has
    String m_start_script;                           // +0xA4, a script's function for each
    String m_end_script;                             // +0xB8
    String m_skip_script;                            // +0xCC
    String m_last_script;                            // +0xE0
    bool m_is_under_way = false;                     // +0xF4
    bool m_is_over = false;                          // +0xF5
    float m_time = 0;                                // +0xF8, seconds into it
    bool m_went_to_its_end = false;                  // +0xFC
    int32_t m_main = 0;                              // +0x100, by whose action it goes; a pointer in the original
    // +0x104 not kept, 4 bytes: its lights
    bool m_shows_level = true;                       // +0x108
    bool m_can_be_skipped = false;                   // +0x109. @ 0x0059C40C
    Vector3 m_at{0, 0, 0};                           // +0x10C, where the scene is
    bool m_effects_begin_off = false;                // +0x12C, of an actor that has played before
    bool m_has_file_colors = false;                  // +0x12D, their materials begin with their files' colors, and those that move from their first frame
    // +0x118 not kept, 20 bytes: not known
    // +0x12E not kept, 1 byte: whether the world's own light shines in it; never, whatever the file says
    bool m_own_light_was_on = false;                 // +0x12F
    float m_leave_time = -1.0f;                      // +0x130, seconds before the end from which the camera goes to where it is next
    float m_enter_time = -1.0f;                      // +0x134, seconds in which it comes from where it was
    float m_enter_factor = -1.0f;                    // +0x138, or how fast; both below 0: it is there at once
    float m_nearest = 0;                             // +0x13C, the camera's before
    float m_farthest = 0;                            // +0x140
    bool m_ear_is_placed = false;                    // +0x144
    float m_ear_before_target = 200.0f;              // +0x148, how far before what the camera looks at the ear is at first
    float m_ear_nearest = -1.0f;                     // +0x14C, to the target; below 0: it doesn't matter
    float m_ear_farthest = -1.0f;                    // +0x150
    float m_ear_share = -1.0f;                       // +0x154, of the way from the camera to the target
    bool m_keeps_slanted_view = true;                // +0x158
    float m_slanted_view_before = 0;                 // +0x15C
    // +0x160 not kept, 8 bytes: the game's camera and the controller that has the file, which ours looks for each time
    StringId m_pack;                                 // +0x168, which has its files; empty: none
    // +0x17C not kept, 20 bytes: the pack's twin, which has the same name but for its end
    String m_name;                                   // +0x190, the file
    // +0x1A4 not kept, 1 byte: nobody was found who asks for it
    bool m_ends_music = false;                       // +0x1A5, as it is skipped
    // +0x1A6 not kept, 1 byte: asked for as it is skipped, and nothing comes of it
    bool m_comes_back = true;                        // +0x1A7, the picture, by itself after a skip
    // +0x1A8 not kept, 96 bytes: the frames at which it stands, texts by name and an ear of its own
    bool m_about_camera = false;                     // +0x208, it is drawn from where the camera is
    bool m_is_unseen = false;                        // ours alone: the camera stays out of it

 private:
    const TakeActor* main() const { return const_cast<Take*>(this)->main(); }
    TakeActor* main() { return size_t(m_main) < m_actors.size() ? &m_actors[size_t(m_main)] : nullptr; }
    bool someone_stands_for_player() const;
    void cast_comes();                               // in 0x001BA3F4
    void cast_goes();                                // in 0x0013FFB4
    void run_to_end(bool tells_all);                 // in 0x0059CAC0
    void cast_begins(TakeActor& actor);              // @ 0x001EAE3C, and inline in 0x001D78C0
    void bind(TakeActor& actor);                     // @ 0x001EB080
    void pass_frames(TakeActor& actor, int32_t from, int32_t to);   // @ 0x001EAFA0
    void step_other(TakeActor& actor, float delta);  // @ 0x001D7B50
    void take_place(TakeActor& actor);               // whom it stands for is put where it ends. @ 0x001FA324
    void hand_over(TakeActor& actor);                // @ 0x001D7EE0
    void actor_ends(TakeActor& actor);               // inline in 0x0013FFB4, twice
};

// *0x0076F320
class Cutscenes {
 public:
    using ReadTake = std::function<bool(const String& name, Take& take)>;

    void start(ReadTake read) { m_read = std::move(read); }
    // By a script, for the first take, and by the manager for each next one. False while the player is dead. @ 0x00162A1C, and with it 0x00182740
    bool launch(const String& name);
    // Of the take that plays: the first whose name has that in it, before the first _. @ 0x002EDAD0, 0x0059C930
    void show_actor(const String& like, bool seen, bool animates_again) { m_take.show_actor(like, seen, animates_again); }
    bool plays() const { return m_plays; }           // not while the script at a take's end is called
    bool is_skipping() const { return m_is_skipping; }
    // Once in a step of the world, before the entities, while one plays. @ 0x002EDC8C
    void step(float delta);
    // Another take comes next, and the one that plays ends at once. When none plays it begins. @ 0x002ECE3C
    void change(const String& name);
    // While a cutscene plays: once the player presses what that action is on, the script is called. @ 0x002ED5F0
    void wait_for(PlayerAction action, const String& script);
    // The player pressed START. The first time a text says that the next one skips it. @ 0x002ED658
    void ask_to_skip();
    const Take& take() const { return m_take; }
    const std::vector<std::shared_ptr<CastMember>>& cast() const { return m_cast; }
    // Who takes steps while a cutscene plays, when nobody else does. Once a take has begun, from its next step on; else at once.
    void step_too(CEntity& entity);                  // @ 0x00183958
    void step_no_more(const CEntity& entity);        // @ 0x00162928
    void forget_who_steps() { m_stepped.clear(); }   // as the level goes. In 0x00132594
    void end();                                      // ours alone: with the game

 private:
    void play(float delta);                          // @ 0x002ECE90
    void pass_over();                                // the same with 0x0059CAC0, for one that isn't ported
    void step_skip(float delta);                     // the picture goes dark, then all takes are skipped at once. @ 0x002ECAD4
    void tell_of_skip(bool tells);                   // the text comes, for 2 seconds, or goes. Inline where it is asked for
    bool take_is_over();                             // whether another follows it. The second half of 0x002ECE90
    void let_step_too();                             // @ 0x002ED2E8
    void weapons_go_on_or_end();                     // in 0x00182740, with 0x001BB220 and 0x001BB5A0
    void hear();                                     // the end of 0x002ECE90
    void wait_no_more();                             // inline in 0x002ECE90 and 0x002ED96C
    void finish();                                   // the last take is over. @ 0x002ED96C

    ReadTake m_read;                                 // ours alone: the original has a sub-area's takes loaded before
    Take m_take;                                     // +0x00
    bool m_plays = false;                            // that there is one there
    std::vector<std::shared_ptr<CastMember>> m_cast;   // ours alone: whoever played in its takes so far, as a sound that one began goes on in the next
    std::vector<EntityHandle> m_stepped;             // +0x34
    std::vector<EntityHandle> m_stepped_soon;        // +0x4C
    // +0x60 not kept, 28 bytes: where the camera is, which way it looks and how wide it sees, for three functions of the scripts that aren't ported (0x0023E74C, 0x0023E6F0, 0x0023E728)
    bool m_player_told = false;                      // +0x7C
    uint16_t m_waits_for = 0;                        // +0xB4, a PlayerAction; 0: for nothing
    String m_heard_script;                           // +0xB8
    InputListener m_input;                           // +0xD0, only while it waits
    bool m_skips = false;                            // +0xC38, from the second press until it is done
    float m_dark_in = 0;                             // +0xC3C, seconds until the picture is dark
    float m_asks_for = 0;                            // +0xC40, seconds in which a second press skips
    bool m_is_skipping = false;                      // +0xC44, while the scripts of one that is skipped are called: no fade begins
};
extern Cutscenes g_cutscenes;
extern bool g_plays_takes;                           // ours alone: off, all of them are passed over
extern std::string_view g_passed_over[3];            // ours alone: so are those whose files' names begin like one of these; empty: none

}  // namespace msr::game
