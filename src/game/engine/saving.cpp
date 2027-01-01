#include "game/engine/saving.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "game/base/small_letters.h"
#include "game/data/file_reader.h"
#include "game/engine/blackboard.h"
#include "game/menus/menu_calls.h"
#include "game/script/script_host.h"
#include "game/world/component.h"

namespace msr::game {
namespace {

using file::SaveKeeper;

const std::string kSettings = "pkprfl.bmssv", kCommon = "common.bmssv";     // the files that every save has

bool can_be_read(const SaveKeeper::Bytes& bytes) {
    Blackboard scratch;
    data::FileReader from(bytes);
    return scratch.read(from);
}

void say(const char* what, const std::string& profile) { std::fprintf(stderr, what, profile.c_str()); }

}  // namespace

Saving& saving() {
    static Saving its;
    return its;
}

void Saving::keep_in(file::Storage* storage) {
    writer_.reset();                                 // after what it is writing, as the storage may go now
    waits_ = is_done_ = is_written_ = false;
    given_.clear();
    finished_ = {};
    storage_ = storage;
    keeper_ = storage ? std::make_unique<SaveKeeper>(*storage, can_be_read) : nullptr;
}

bool save_is_going_on() { return saving().is_going_on(); }

bool Saving::ask(const String& profile, std::span<Blackboard* const> boards, Finished finished, bool rest_stays) {
    if (!keeper_ || !*profile.c_str()) {
        log_once("The game isn't saved: there is no folder for saves, or no file was chosen");
        return false;
    }
    finish();
    tell();
    profile_ = profile.c_str();
    boards_.assign(boards.begin(), boards.end());
    finished_ = std::move(finished);
    rest_stays_ = rest_stays;
    waits_ = is_new_ = true;
    return true;
}

// The original writes only the packages that changed, over the files that are there. Ours writes them all, as the save before stays as it is.
bool Saving::gather(SaveKeeper::Files* files) {
    if (rest_stays_ && find(String(profile_.c_str()), {kSettings, kCommon}, files) != Found::kWhole) return false;
    for (Blackboard* const board : boards_)
        for (const auto& [name, package] : board->files()) {
            MemoryStream bytes;
            board->write(package, bytes);
            SaveKeeper::Bytes held(bytes.data(), bytes.data() + bytes.place());
            const auto same = std::find_if(files->begin(), files->end(), [&](const auto& each) { return each.first == name; });
            if (same != files->end()) same->second = std::move(held);
            else files->emplace_back(name, std::move(held));
        }
    return true;
}

// The thread can't look whether the game can read a file, as that makes string ids: it is looked at here, before.
void Saving::write(bool may_be_beside) {
    waits_ = false;
    SaveKeeper::Files files;
    if (!gather(&files)) return is_done(false);
    if (!may_be_beside || !beside_game_ || rest_stays_) return write_at_once(files);
    if (!std::ranges::all_of(files, [](const auto& each) { return can_be_read(each.second); })) return is_done(false);
    if (!writer_) writer_ = std::make_unique<file::SaveWriter>(*storage_);
    if (!writer_->begin({profile_, files, !set_aside_.empty() && set_aside_ == profile_})) return write_at_once(files);
    given_ = std::move(files);
    is_written_ = true;
}

void Saving::write_at_once(const SaveKeeper::Files& files) { is_done(keeper_->write(profile_, files, !set_aside_.empty() && set_aside_ == profile_)); }

// A save of the console's that is in the way is looked at by the game, once: the next one has our file.
void Saving::take(file::SaveWriter::Result result) {
    is_written_ = false;
    const SaveKeeper::Files files = std::exchange(given_, {});
    if (result == file::SaveWriter::Result::kMustBeRead) write_at_once(files);
    else is_done(result == file::SaveWriter::Result::kGood);
}

void Saving::is_done(bool good) {
    good_ = good, is_done_ = true;
    if (good && set_aside_ == profile_) set_aside_.clear();
}

void Saving::step() {
    if (is_written_)
        if (const auto result = writer_->result()) take(*result);
    if (waits_ && !is_new_) write(true);
    is_new_ = false;
}

void Saving::wait_for_thread() {
    if (is_written_) take(writer_->wait());
}

void Saving::finish() {
    wait_for_thread();
    if (waits_) write(false);
}

// What the original does with the 3DS's devices after an error and after a load has no use here. FIX (A): whoever asked is told of an error too; the original says
// nothing to them, and they wait for good.
void Saving::tell() {
    if (!is_done_) return;
    is_done_ = false;
    if (!good_) {
        say("The game could not be saved in \"%s\". The save before it is still there.\n", profile_);
        constexpr int32_t kWrites = 1, kFailed = 5;
        script::call("guicallbacks.OnASyncOpIOError", {kWrites, kFailed});
    }
    if (const Finished finished = std::move(finished_)) finished(good_);
}

Saving::Found Saving::find(const String& profile, const std::vector<std::string>& names, SaveKeeper::Files* files) {
    if (!keeper_ || !*profile.c_str()) return Found::kNothing;
    bool damaged = false;
    const auto which = keeper_->read(profile.c_str(), names, files, &damaged);
    if (damaged) say(which == SaveKeeper::Which::kNone ? "The save \"%s\" is damaged, and there is none before it that is whole. Nothing was changed.\n"
                                                      : "The save \"%s\" is damaged, so the one before it is used. The damaged one is still there.\n", profile.c_str());
    else if (which == SaveKeeper::Which::kUnfinished || which == SaveKeeper::Which::kBefore) say("The last save of \"%s\" was cut off, so the newest one that is whole is used.\n", profile.c_str());
    return which != SaveKeeper::Which::kNone ? Found::kWhole : damaged ? Found::kDamaged : Found::kNothing;
}

Saving::Found Saving::look_into(const String& profile, Blackboard& settings, Blackboard& common) {
    wait_for_thread();
    SaveKeeper::Files files;
    const Found found = find(profile, {kSettings, kCommon}, &files);
    for (const auto& [name, bytes] : files) {
        data::FileReader from(bytes);
        if (name == kSettings) settings.read(from);
        else if (name == kCommon) common.read(from);
    }
    return found;
}

bool Saving::erase(const String& profile) {
    wait_for_thread();
    if (!keeper_ || !*profile.c_str()) return false;
    if (!keeper_->erase(profile.c_str())) {
        say("The save \"%s\" could not be erased: its folder can't be moved. It is as it was.\n", profile.c_str());
        return false;
    }
    if (set_aside_ == profile.c_str()) set_aside_.clear();
    return true;
}

// It is read back like any save before it takes its place. @ 0x002F73BC
bool Saving::copy(const String& from, const String& to) {
    wait_for_thread();
    if (!keeper_ || !*to.c_str() || from == to.c_str()) return false;
    SaveKeeper::Files files;
    if (find(from, {kSettings, kCommon}, &files) != Found::kWhole || !keeper_->write(to.c_str(), files, true, true)) {
        say("The save \"%s\" could not be copied. All saves are as they were.\n", from.c_str());
        return false;
    }
    if (set_aside_ == to.c_str()) set_aside_.clear();
    return true;
}

bool Saving::read(const String& profile, std::span<Blackboard* const> boards) {
    wait_for_thread();
    set_aside_.clear();
    for (Blackboard* const board : boards) board->clear();
    std::vector<std::string> names;
    for (Blackboard* const board : boards)
        for (const auto& [name, package] : board->files())
            if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    SaveKeeper::Files files;
    if (find(profile, names, &files) != Found::kWhole) return false;
    for (Blackboard* const board : boards)
        for (const auto& [name, package] : board->files())
            for (const auto& [held, bytes] : files)
                if (held == name) {
                    data::FileReader from(bytes);
                    board->read(from);
                }
    return true;
}

}  // namespace msr::game
