// The player's saves, by ours alone: a write that stops after each of its steps, damaged and cut files, saves without a proof of ours, and the request that the game makes.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <random>
#include <string>

#include "game/data/file_reader.h"
#include "game/engine/blackboard.h"
#include "game/engine/saving.h"
#include "game/file/save_keeper.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;
using file::SaveKeeper, file::Status;
using Bytes = SaveKeeper::Bytes;
using Files = SaveKeeper::Files;
using Which = SaveKeeper::Which;

namespace {

int failed = 0;
void check(bool good, const std::string& what) {
    if (!good && ++failed < 20) std::printf("FAIL: %s\n", what.c_str());
}

// Files in memory. From the n-th change on nothing works any more; the change at which it stops leaves a file cut in half, or a folder half removed.
struct Memory : file::Storage {
    std::map<std::string, Bytes> held;
    int changes = 0, stops_at = -1, fails_at = -1;   // one change fails, and what comes after it works
    bool broken = false;

    bool stops() { return changes++ == stops_at; }
    Status read(const std::string& path, Bytes* out) override {
        const auto it = held.find(path);
        if (broken || it == held.end()) return broken ? Status::Failed : Status::NotFound;
        *out = it->second;
        return Status::Ok;
    }
    Status size(const std::string& path, uint64_t* out) override {
        Bytes bytes;
        const Status status = read(path, &bytes);
        *out = bytes.size();
        return status;
    }
    Status write(const std::string& path, const uint8_t* data, size_t size) override {
        if (broken) return Status::NoSize;
        broken = stops();
        held[path] = Bytes(data, data + (broken ? size / 2 : size));
        return broken ? Status::NoSize : Status::Ok;
    }
    std::vector<std::string> in(const std::string& folder) const {
        std::vector<std::string> names;
        for (const auto& [name, bytes] : held)
            if (name.starts_with(folder + "/")) names.push_back(name);
        return names;
    }
    std::vector<std::string> files(const std::string& folder) override {
        std::vector<std::string> names = in(folder);
        for (std::string& name : names) name = name.substr(folder.size() + 1);
        return names;
    }
    bool has_folder(const std::string& folder) override { return !in(folder).empty(); }
    Status move(const std::string& folder, const std::string& to) override {
        if (changes == fails_at) return ++changes, Status::NoSize;
        if (broken || has_folder(to) || (broken = stops())) return Status::NoSize;
        for (const std::string& name : in(folder)) held[to + name.substr(folder.size())] = std::move(held[name]), held.erase(name);
        return Status::Ok;
    }
    Status remove_folder(const std::string& folder, const std::string& last) override {
        if (broken) return Status::NoSize;
        std::vector<std::string> names = in(folder);
        std::erase(names, folder + "/" + last), names.push_back(folder + "/" + last);
        for (const std::string& name : names) {
            if ((broken = stops())) return Status::NoSize;
            held.erase(name);
        }
        return Status::Ok;
    }
};

Bytes bytes_of(const std::string& text) { return Bytes(text.begin(), text.end()); }
bool reads(const Bytes& bytes) { return bytes.size() > 4 && !std::memcmp(bytes.data(), "good", 4); }
Files save_number(int i) { return {{"a", bytes_of("good a " + std::to_string(i))}, {"b", bytes_of("good and longer b " + std::to_string(i * 77))}}; }
const std::vector<std::string> kNames = {"a", "b"};

struct Found {
    Which which;
    Files files;
    bool damaged;
};
Found look(file::Storage& storage) {
    Found found{};
    found.which = SaveKeeper(storage, reads).read("p", kNames, &found.files, &found.damaged);
    return found;
}

void every_stop(const std::string& what, const Memory& before, const Files* had, const Files& next) {
    int stops = 0;
    for (;; ++stops) {
        Memory storage = before;
        storage.changes = 0, storage.stops_at = stops;
        const bool good = SaveKeeper(storage, reads).write("p", next);
        const bool ended = !storage.broken;
        storage.broken = false, storage.stops_at = -1;
        const std::string where = what + ", stopped at " + std::to_string(stops);
        const auto kept = storage.held;
        const Found found = look(storage);
        check(storage.held == kept, where + ": reading changes nothing");
        const bool is_new = found.which != Which::kNone && found.files == next, is_old = had ? found.which != Which::kNone && found.files == *had : found.which == Which::kNone;
        check(good ? is_new : is_new || is_old, where + ": the save before or the new one is read");
        check(good == ended, where + ": it says whether it worked");
        const Files after = save_number(1000 + stops);
        check(SaveKeeper(storage, reads).write("p", after) && look(storage).which == Which::kLast && look(storage).files == after, where + ": the next save works");
        if (had || is_new) {
            for (const std::string& name : storage.in("p")) storage.held[name].resize(1);
            const Found second = look(storage);
            check(second.which == Which::kBefore && second.damaged && (second.files == next || (had && second.files == *had)), where + ": and the one before it is still there");
        }
        if (ended) break;
    }
    std::printf("%s: %d stops\n", what.c_str(), stops);
    check(stops >= 4, what + ": it was stopped");
}

void stops() {
    Memory none, one, two, damaged, foreign;
    const Files first = save_number(1), second = save_number(2), third = save_number(3);
    every_stop("the first save", none, nullptr, first);
    check(SaveKeeper(one, reads).write("p", first), "the first is written");
    every_stop("the second", one, &first, second);
    two = one;
    check(SaveKeeper(two, reads).write("p", second), "the second is written");
    every_stop("the third", two, &second, third);
    damaged = two;
    damaged.held["p/a"][5] ^= 1;
    every_stop("over a damaged one", damaged, &first, third);
    check(SaveKeeper(damaged, reads).write("p", third) && !damaged.in("p.aside-1").empty(), "the damaged one is kept");
    for (const auto& [name, bytes] : first) foreign.held["p/" + name] = bytes;
    every_stop("over one of the console", foreign, &first, second);
    check(SaveKeeper(foreign, reads).write("p", second) && SaveKeeper(foreign, reads).write("p", third) && foreign.in("p.aside-1").size() == 2, "the console's is never deleted");
}

// All bytes of the folder, by the names in it.
std::map<std::string, Bytes> folder_in(const std::map<std::string, Bytes>& held, const std::string& folder) {
    std::map<std::string, Bytes> its;
    for (const auto& [name, bytes] : held)
        if (name.starts_with(folder + "/")) its[name.substr(folder.size() + 1)] = bytes;
    return its;
}

// Another game takes the place of the one in `before`: what was there is set aside as `aside`, whatever stops or fails on the way.
void another_game(const std::string& what, const Memory& before, const Files& had, const std::string& aside) {
    const Files next = save_number(50);
    const auto last = folder_in(before.held, "p"), older = folder_in(before.held, "p.before");
    const auto write = [&](Memory& storage) { return SaveKeeper(storage, reads).write("p", next, true); };
    const auto all_is_aside = [&](const Memory& storage) {
        return look(const_cast<Memory&>(storage)).files == next && folder_in(storage.held, aside) == last && folder_in(storage.held, aside + ".before") == older && folder_in(storage.held, "p.before").empty();
    };
    Memory good = before;
    check(write(good) && all_is_aside(good), what + ": it is set aside");
    int stops = 0, failures = 0;
    for (bool ended = false; !ended; ++stops) {
        Memory storage = before;
        storage.changes = 0, storage.stops_at = stops;
        const bool is_written = write(storage);
        ended = !storage.broken;
        storage.broken = false, storage.stops_at = -1;
        const std::string where = what + ", stopped at " + std::to_string(stops);
        check(is_written == ended, where + ": it says whether it worked");
        const Found found = look(storage);
        check(found.which != Which::kNone && (found.files == had || found.files == next), where + ": the old game or the new one is read");
        check(folder_in(storage.held, "p") == last || folder_in(storage.held, aside) == last, where + ": nothing of the old one is lost");
        check(older.empty() || folder_in(storage.held, "p.before") == older || folder_in(storage.held, aside + ".before") == older, where + ": nor of the one before it");
    }
    for (bool ended = false; !ended; ++failures) {
        Memory storage = before;
        storage.changes = 0, storage.fails_at = failures;
        ended = write(storage) && storage.changes <= failures;
        if (ended) break;
        const std::string where = what + ", with a failure at " + std::to_string(failures);
        if (look(storage).files == next) continue;   // that change was no move
        auto kept = storage.held;
        std::erase_if(kept, [](const auto& each) { return each.first.starts_with("p.new/"); });
        check(kept == before.held, where + ": all is where it was");
        storage.fails_at = -1;
        check(write(storage) && all_is_aside(storage), where + ": and the next time it works");
    }
    std::printf("%s: %d stops, %d failures\n", what.c_str(), stops, failures);
    check(stops >= 5 && failures >= 5, what + ": it was stopped");
}

void other_games() {
    Memory one, two, taken, foreign;
    const Files first = save_number(1), second = save_number(2);
    check(SaveKeeper(one, reads).write("p", first), "one is written");
    another_game("another game over one save", one, first, "p.erased-1");
    two = one;
    check(SaveKeeper(two, reads).write("p", second), "and a second");
    another_game("another game over two saves", two, second, "p.erased-1");
    taken = two;
    taken.held["p.erased-1.before/a"] = taken.held["p.erased-2/a"] = bytes_of("an older one");
    another_game("another game, with two names taken", taken, second, "p.erased-3");
    Memory damaged = two;
    damaged.held["p/a"][5] ^= 1;
    another_game("another game, with the last save damaged", damaged, first, "p.erased-1");
    for (const auto& [name, bytes] : first) foreign.held["p/" + name] = bytes;
    foreign.held["p/of the console.txt"] = bytes_of("x");
    another_game("another game over one of the console", foreign, first, "p.erased-1");
}

// A save is erased: nothing is read any more, and all that was there is found under `aside`, whatever stops or fails on the way.
void erased(const std::string& what, const Memory& before, const std::string& aside, const std::string& last) {
    const std::vector<std::string> endings = {"", ".before", ".new"};
    const auto place_of = [&](const std::string& ending) { return ending == last ? aside : aside + ending; };
    const auto erase = [](Memory& storage) { return SaveKeeper(storage, reads).erase("p"); };
    const auto is_gone = [&](Memory& storage) {
        for (const std::string& ending : endings) {
            const auto had = folder_in(before.held, "p" + ending);
            if (storage.has_folder("p" + ending) || (!had.empty() && folder_in(storage.held, place_of(ending)) != had)) return false;
        }
        return look(storage).which == Which::kNone && storage.held.size() == before.held.size();
    };
    Memory good = before;
    check(erase(good) && is_gone(good), what + ": it is set aside, and nothing is read");
    check(SaveKeeper(good, reads).write("p", save_number(60)) && look(good).files == save_number(60) && !good.has_folder("p.before"), what + ": a new game can be saved there");
    int stops = 0, failures = 0;
    for (bool ended = false; !ended; ++stops) {
        Memory storage = before;
        storage.changes = 0, storage.stops_at = stops;
        const bool said = erase(storage);
        ended = !storage.broken;
        storage.broken = false, storage.stops_at = -1;
        const std::string where = what + ", stopped at " + std::to_string(stops);
        check(!ended || said, where + ": it says that it worked");
        for (const std::string& ending : endings) {
            const auto had = folder_in(before.held, "p" + ending);
            check(folder_in(storage.held, "p" + ending) == had || folder_in(storage.held, place_of(ending)) == had, where + ": nothing is lost of p" + ending);
        }
    }
    for (bool ended = false; !ended; ++failures) {
        Memory storage = before;
        storage.changes = 0, storage.fails_at = failures;
        ended = erase(storage);
        if (ended) break;
        const std::string where = what + ", with a failure at " + std::to_string(failures);
        check(storage.held == before.held, where + ": all is where it was");
        storage.fails_at = -1;
        check(erase(storage) && is_gone(storage), where + ": and the next time it works");
    }
    std::printf("%s: %d stops, %d failures\n", what.c_str(), stops, failures);
}

void erasing() {
    Memory one, foreign;
    check(SaveKeeper(one, reads).write("p", save_number(1)), "one is written");
    erased("erasing one save", one, "p.erased-1", "");
    Memory two = one;
    check(SaveKeeper(two, reads).write("p", save_number(2)), "and a second");
    erased("erasing two saves", two, "p.erased-1", "");
    Memory damaged = two;
    for (const std::string& name : damaged.in("p.before")) damaged.held["p.new" + name.substr(8)] = damaged.held[name];
    damaged.held["p/a"][5] ^= 1;
    erased("erasing a damaged one, with a whole one before it and a new one", damaged, "p.erased-1", "");
    damaged.held["p.before/a"][5] ^= 1, damaged.held["p.new/a"][5] ^= 1;
    erased("erasing three damaged ones", damaged, "p.erased-1", "");
    Memory only_before = two;
    std::erase_if(only_before.held, [](const auto& each) { return each.first.starts_with("p/"); });
    erased("erasing where only the one before is left", only_before, "p.erased-1", ".before");
    Memory taken = two;
    taken.held["p.erased-1.new/a"] = bytes_of("an older one");
    Memory with_names = taken;
    check(SaveKeeper(with_names, reads).erase("p") && with_names.has_folder("p.erased-2") && with_names.has_folder("p.erased-2.before") && with_names.held.at("p.erased-1.new/a") == bytes_of("an older one"),
          "a name that is taken is left");
    for (const auto& [name, bytes] : save_number(1)) foreign.held["p/" + name] = bytes;
    foreign.held["p/of the console.txt"] = bytes_of("x");
    erased("erasing one of the console", foreign, "p.erased-1", "");
    Memory nothing;
    check(SaveKeeper(nothing, reads).erase("p") && nothing.held.empty(), "where nothing is, nothing is erased");
}

// "s" is copied to "p", in each of whose states `before` is, whatever stops or fails on the way: "s" stays as it is, and nothing of "p" is lost.
void copied(const std::string& what, const Memory& before, const std::string& taken_from) {
    const auto source = folder_in(before.held, taken_from), last = folder_in(before.held, "p"), older = folder_in(before.held, "p.before");
    const auto copy = [](Memory& storage) {
        saving().keep_in(&storage);
        const bool good = saving().copy(String("s"), String("p"));
        saving().keep_in(nullptr);
        return good;
    };
    const auto source_stays = [&](const Memory& storage) { return folder_in(storage.held, "s") == folder_in(before.held, "s") && folder_in(storage.held, "s.before") == folder_in(before.held, "s.before"); };
    const auto is_done = [&](const Memory& storage) {
        const bool is_aside = last.empty() || (folder_in(storage.held, "p.erased-1") == last && folder_in(storage.held, "p.erased-1.before") == older);
        return source_stays(storage) && folder_in(storage.held, "p") == source && folder_in(storage.held, "p.before").empty() && is_aside;
    };
    Memory good = before;
    check(copy(good) && is_done(good), what + ": it is there, byte for byte, and what was there is set aside");
    int stops = 0, failures = 0;
    for (bool ended = false; !ended; ++stops) {
        Memory storage = before;
        storage.changes = 0, storage.stops_at = stops;
        const bool said = copy(storage);
        ended = !storage.broken;
        const std::string where = what + ", stopped at " + std::to_string(stops);
        check(said == ended && source_stays(storage), where + ": it says whether it worked, and the source stays");
        check(folder_in(storage.held, "p") == last || folder_in(storage.held, "p.erased-1") == last, where + ": nothing of the old one is lost");
        check(folder_in(storage.held, "p.before") == older || folder_in(storage.held, "p.erased-1.before") == older, where + ": nor of the one before it");
    }
    for (; failures < 40; ++failures) {
        Memory storage = before;
        storage.changes = 0, storage.fails_at = failures;
        if (copy(storage)) continue;   // that change was no move
        const std::string where = what + ", with a failure at " + std::to_string(failures);
        check(storage.held == before.held, where + ": all is as it was");
        storage.fails_at = -1;
        check(copy(storage) && is_done(storage), where + ": and the next time it works");
    }
    std::printf("%s: %d stops\n", what.c_str(), stops);
    check(stops >= 4, what + ": it was stopped");
}

void copying() {
    Blackboard profile, save;
    profile.set_file(String("pkprfl"), String(".bmssv")), save.set_file(String("common"), String(".bmssv"));
    Blackboard* const boards[] = {&profile, &save};
    const auto write = [&](Memory& storage, const char* name, int32_t number) {
        save.set(StringId("HERS").hash(), StringId("it"), number);
        saving().keep_in(&storage);
        check(saving().ask(String(name), boards, {}), "one is asked for");
        saving().finish();
        saving().keep_in(nullptr);
    };
    Memory source;
    write(source, "s", 1), write(source, "s", 2);
    copied("copying where nothing is", source, "s");
    Memory used = source;
    write(used, "p", 3), write(used, "p", 4);
    copied("copying over two saves", used, "s");
    Memory damaged = used;
    damaged.held["p/common.bmssv"].back() ^= 1, damaged.held["p.before/common.bmssv"].back() ^= 1;
    copied("copying over damaged ones", damaged, "s");
    Memory foreign = source;
    for (const auto& [name, bytes] : folder_in(source.held, "s")) foreign.held["p/" + name] = bytes;
    foreign.held.erase("p/" + std::string(SaveKeeper::kProof)), foreign.held["p/of the console.txt"] = bytes_of("x");
    copied("copying over one of the console", foreign, "s");
    Memory cut = used;
    cut.held["s/common.bmssv"].back() ^= 1;
    copied("copying one whose last is damaged", cut, "s.before");
    cut.held["s.before/common.bmssv"].back() ^= 1;
    const auto kept = cut.held;
    saving().keep_in(&cut);
    check(!saving().copy(String("s"), String("p")) && !saving().copy(String("p"), String("p")) && !saving().copy(String("none"), String("p")) && cut.held == kept,
          "a damaged one, one onto itself and one that isn't there are not copied");
    saving().keep_in(nullptr);
}

// Only the profile is asked for: the new save has the other file of the one before as it was. Whatever stops, one of the two can be read; without a whole save nothing is written.
void one_board() {
    Blackboard profile, save;
    profile.set_file(String("pkprfl"), String(".bmssv")), save.set_file(String("common"), String(".bmssv"));
    Blackboard *const both[] = {&profile, &save}, *const only[] = {&profile};
    const StringId kHers("HERS"), kIt("it");
    std::string told;
    lua_State* const L = lua::g_state = lua::new_state();   // a failure is told to a script
    const auto ask = [&told](Memory& storage, std::span<Blackboard* const> boards, bool rest_stays) {
        told.clear();
        saving().keep_in(&storage);
        saving().ask(String("p"), boards, [&told](bool good) { told += good ? "good " : "bad "; }, rest_stays);
        saving().finish(), saving().tell();
        saving().keep_in(nullptr);
        return told == "good ";
    };
    Memory storage;
    check(!ask(storage, only, true) && told == "bad " && storage.held.empty(), "without a save the profile alone isn't written");
    for (int32_t i = 1; i <= 2; ++i) {
        profile.set(kHers.hash(), kIt, i), save.set(kHers.hash(), kIt, 10 * i);
        check(ask(storage, both, false), "both are written");
    }
    const Memory before = storage;
    const std::string profile_at = "p/pkprfl.bmssv", save_at = "p/common.bmssv";
    profile.set(kHers.hash(), kIt, int32_t{3}), save.set(kHers.hash(), kIt, int32_t{30});
    check(ask(storage, only, true) && storage.held.at(save_at) == before.held.at(save_at) && storage.held.at(profile_at) != before.held.at(profile_at), "the profile alone changes");
    check(folder_in(storage.held, "p.before") == folder_in(before.held, "p"), "and the save before is kept whole");
    const Bytes changed = storage.held.at(profile_at);
    int stops = 0;
    for (bool ended = false; !ended; ++stops) {
        Memory one = before;
        one.changes = 0, one.stops_at = stops;
        ended = ask(one, only, true);
        one.broken = false, one.stops_at = -1;
        SaveKeeper::Files files;
        bool damaged = false;
        const auto can_be_read = [](const Bytes& bytes) {
            Blackboard scratch;
            data::FileReader from(bytes);
            return scratch.read(from);
        };
        const Which which = SaveKeeper(one, can_be_read).read("p", {"pkprfl.bmssv", "common.bmssv"}, &files, &damaged);
        const auto file = [&files](const char* name) {
            for (const auto& [its, bytes] : files)
                if (its == name) return bytes;
            return Bytes{};
        };
        const Bytes its = file("pkprfl.bmssv");
        check(which != Which::kNone && file("common.bmssv") == before.held.at(save_at) && (its == changed || (!ended && its == before.held.at(profile_at))), "the profile alone, stopped at " + std::to_string(stops));
    }
    std::printf("the profile alone: %d stops\n", stops);
    check(stops >= 5, "it was stopped");
    Memory damaged = before;
    damaged.held[save_at].back() ^= 1, damaged.held["p.before/common.bmssv"].back() ^= 1;
    const auto kept = damaged.held;
    check(!ask(damaged, only, true) && damaged.held == kept, "over damaged saves nothing is written");
    lua_close(L);
    lua::g_state = nullptr;
}

void damage() {
    Memory good;
    const Files first = save_number(1), second = save_number(2);
    check(SaveKeeper(good, reads).write("p", first) && SaveKeeper(good, reads).write("p", second), "two are written");
    int cases = 0;
    const auto is_first = [&](Memory& storage, const std::string& what) {
        ++cases;
        const auto kept = storage.held;
        const Found found = look(storage);
        check(found.which == Which::kBefore && found.damaged && found.files == first && storage.held == kept, what + ": the one before is read");
        for (const char* const only : {"a", "b"}) {
            Files files;
            bool damaged = false;
            check(SaveKeeper(storage, reads).read("p", {only}, &files, &damaged) == Which::kBefore && damaged && files == first, what + ": also if only " + only + " is asked for");
        }
    };
    for (const std::string& name : good.in("p")) {
        const size_t size = good.held[name].size();
        for (size_t i = 0; i < size; ++i) {
            Memory changed = good, cut = good;
            changed.held[name][i] ^= uint8_t(1 << i % 8), cut.held[name].resize(i);
            is_first(changed, name + " changed at " + std::to_string(i));
            is_first(cut, name + " cut at " + std::to_string(i));
        }
        if (name == "p/" + std::string(SaveKeeper::kProof)) continue;
        Memory without = good;
        without.held.erase(name);
        is_first(without, name + " missing");
    }
    Memory foreign = good;
    foreign.held.erase("p/" + std::string(SaveKeeper::kProof));
    check(look(foreign).which == Which::kLast && look(foreign).files == second, "without a proof it is taken if it can be read");
    foreign.held["p/b"][0] = 'x';
    is_first(foreign, "without a proof, and it can't be read");
    std::printf("%d damaged saves\n", cases);
}

void on_the_disk(const std::filesystem::path& folder) {
    const auto storage = open_save_files(folder.string() + "/");
    for (int i = 1; i <= 3; ++i) {
        const Files files = save_number(i);
        check(SaveKeeper(*storage, reads).write("p", files) && look(*storage).which == Which::kLast && look(*storage).files == files, "a save on the disk");
    }
    check(std::distance(std::filesystem::directory_iterator(folder), {}) == 2 && std::filesystem::is_directory(folder / "p.before"), "the last and the one before are there, and nothing else");
    std::filesystem::resize_file(folder / "p" / "a", 3);
    check(look(*storage).which == Which::kBefore && look(*storage).files == save_number(2), "a file is cut off on the disk");
    check(storage->move("p", "../q") != Status::Ok && storage->remove_folder("..", "x") != Status::Ok && storage->move("p", "p.before") != Status::Ok, "nothing leaves the folder, or goes over another");
    std::filesystem::create_directory(folder / "p" / "of the player");
    check(storage->remove_folder("p", SaveKeeper::kProof) != Status::Ok && std::filesystem::is_directory(folder / "p" / "of the player"), "a folder in it isn't removed");
}

void request() {
    Memory storage;
    Blackboard board, profile, board_again, profile_again;
    for (Blackboard* const each : {&board, &board_again}) each->set_file(String("Game"), String(".end"));
    for (Blackboard* const each : {&profile, &profile_again}) each->set_file(String("prof"), String(".end"));
    const StringId kHers("HERS"), kIt("it");
    board.set(kHers.hash(), kIt, 12.5f), profile.set(kHers.hash(), kIt, int32_t{7});
    Blackboard *const boards[] = {&board, &profile}, *const again[] = {&board_again, &profile_again};
    std::string told;
    const auto finished = [&told](bool good) { told += good ? "good " : "bad "; };
    static std::string scripts;
    lua_State* const L = lua::g_state = lua::new_state();
    lua_newtable(L);
    lua_pushcclosure(L, [](lua_State* state) { return scripts += std::to_string(lua_tointeger(state, 1)) + " " + std::to_string(lua_tointeger(state, 2)), 0; }, 0);
    lua_setfield(L, -2, "OnASyncOpIOError");
    lua_setglobal(L, "guicallbacks");
    const auto step = [] { saving().step(), saving().tell(); };

    check(!saving().ask(String("p"), boards, finished) && !saving().is_going_on(), "without a folder nothing is asked for");
    saving().keep_in(&storage);
    check(!saving().ask(String(""), boards, finished) && !saving().read(String("p"), again), "nor without a name, and there is nothing to read");
    check(saving().ask(String("p"), boards, finished) && saving().is_going_on() && storage.held.empty(), "it is asked for");
    step();
    check(saving().is_going_on() && told.empty() && storage.held.empty(), "in the same step nothing is written");
    step();
    check(!saving().is_going_on() && told == "good " && storage.held.contains("p/game.end") && storage.held.contains("p/prof.end"), "in the next it is, and is told of");
    step();
    check(told == "good ", "once");
    float x = 0;
    int32_t i = 0;
    check(saving().read(String("p"), again) && board_again.get(kHers.hash(), kIt, &x) && x == 12.5f && profile_again.get(kHers.hash(), kIt, &i) && i == 7, "what is read is what was written");

    board.set(kHers.hash(), kIt, 13.5f);
    saving().ask(String("p"), boards, finished);
    check(saving().ask(String("p"), boards, finished) && told == "good good ", "a second request ends the first");
    saving().finish();
    check(!saving().is_going_on() && told == "good good ", "what must be over is written at once, and told of in the step");
    saving().tell();
    check(told == "good good good ", "as it is");
    storage.stops_at = storage.changes;
    check(saving().ask(String("p"), boards, finished), "one more is asked for");
    step(), step();
    check(told == "good good good bad " && scripts == "1 5" && !saving().is_going_on(), "that it failed is told as well");
    storage.broken = false;
    check(saving().read(String("p"), again) && board_again.get(kHers.hash(), kIt, &x) && x == 13.5f, "and the save before is there");

    const auto ask_again = [&](bool works) {
        storage.stops_at = works ? -1 : storage.changes;
        saving().ask(String("p"), boards, finished);
        step(), step();
        storage.broken = false;
        return storage.has_folder("p.erased-1");
    };
    saving().set_aside_with_next(String("q"));
    check(!ask_again(true), "what was there is set aside for its own profile only");
    saving().set_aside_with_next(String("p"));
    check(!ask_again(false) && ask_again(true), "and with the first write that works");
    check(ask_again(true) && !storage.has_folder("p.erased-2") && storage.has_folder("p.before"), "once");
    saving().set_aside_with_next(String("p"));
    check(saving().read(String("p"), again) && ask_again(true) && !storage.has_folder("p.erased-2"), "and not after the save was read again");
    saving().keep_in(nullptr);
    lua_close(L);
    lua::g_state = nullptr;
}

}  // namespace

int main() {
    const auto folder = std::filesystem::temp_directory_path() / ("msr_saves_" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(folder);
    stops();
    erasing();
    copying();
    other_games();
    damage();
    on_the_disk(folder);
    request();
    one_board();
    std::filesystem::remove_all(folder);
    std::printf("%d failed\n", failed);
    return failed != 0;
}
