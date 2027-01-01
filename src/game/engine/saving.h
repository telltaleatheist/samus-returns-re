// The game's save: asked for, written in a later step, and told of. docs/saves.md.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "game/base/string.h"
#include "game/file/save_keeper.h"
#include "game/file/save_writer.h"

namespace msr::game {

class Blackboard;

// What the original has as an object with a thread of its own (*0x0076F258) and as the end of its last request (the game's +0x3B4).
// A request waits for the step after the one it was made in. Then it is written at once, or, as in the original, by a thread while the game goes on.
class Saving {
 public:
    // Told once the save is there, or that it couldn't be written.
    using Finished = std::function<void(bool good)>;

    // Where saves are kept; null: nowhere, and nothing can be asked for.
    void keep_in(file::Storage* storage);
    // From the next write on; false, as it is without this: at once, so that tests and recordings play the same each time.
    void write_beside_game(bool on) { beside_game_ = on; }
    bool has_folder() const { return keeper_ != nullptr; }

    // The boards are to be written as `profile`'s save. `rest_stays`: what else is in the newest whole save goes into the new one, too; without one nothing
    // is written. False: it can't be, and `finished` isn't called. @ 0x002F722C, kinds 1 and 4
    bool ask(const String& profile, std::span<Blackboard* const> boards, Finished finished, bool rest_stays = false);
    // The save that is there is another game's: the next write of `profile` that works sets it aside, with the one before it. Reading any save forgets it.
    void set_aside_with_next(const String& profile) { set_aside_ = profile.c_str(); }
    void step();                                                     // what is waiting is written, from the second step on. It doesn't wait for the thread
    bool is_going_on() const { return waits_ || is_written_; }       // @ 0x001348F0
    void finish();                                                   // it is written now, or waited for. @ 0x0011FB00
    void tell();                                                     // whoever asked hears of it, once. @ 0x00116CB0

    // All that is there of its saves is set aside. False: it couldn't be, and is as it was.
    bool erase(const String& profile);
    // The newest whole save of the one is written as the other's, whose own are set aside. False: it couldn't be, and both are as they were.
    bool copy(const String& from, const String& to);
    // Fills the boards from the newest whole save. False, and they are empty, if there is none.
    bool read(const String& profile, std::span<Blackboard* const> boards);
    // The same save as read takes, but only what the title shows: the profile's file and the package "common".
    enum class Found { kNothing, kDamaged, kWhole };
    Found look_into(const String& profile, Blackboard& settings, Blackboard& common);

 private:
    Found find(const String& profile, const std::vector<std::string>& names, file::SaveKeeper::Files* files);
    bool gather(file::SaveKeeper::Files* files);
    void write(bool may_be_beside);                                  // @ 0x003F9ACC
    void write_at_once(const file::SaveKeeper::Files& files);
    void take(file::SaveWriter::Result result);
    void wait_for_thread();                                          // before anything else is done with the saves
    void is_done(bool good);
    file::Storage* storage_ = nullptr;
    std::unique_ptr<file::SaveKeeper> keeper_;
    std::unique_ptr<file::SaveWriter> writer_;                       // from the first save on that it writes
    file::SaveKeeper::Files given_;                                  // what it is writing
    bool beside_game_ = false, is_written_ = false;                  // the last: by the thread, just now
    std::string profile_, set_aside_;
    std::vector<Blackboard*> boards_;
    Finished finished_;
    bool rest_stays_ = false;
    bool waits_ = false, is_new_ = false, is_done_ = false, good_ = false;
};

Saving& saving();

}  // namespace msr::game
