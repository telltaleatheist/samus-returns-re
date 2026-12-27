#include "game/file/save_keeper.h"

#include <algorithm>
#include <cstdio>
#include <optional>
#include <sstream>

#include "game/base/string_id.h"

namespace msr::file {
namespace {

constexpr const char *kHeader = "MSR save 1", *kNew = ".new", *kBeforeIt = ".before", *kAside = ".aside-", *kErased = ".erased-";
constexpr int kMostAside = 1000;

struct Proven {
    std::string name;
    size_t size;
    uint32_t sum;
};

uint32_t sum_of(std::string_view bytes) { return name_hash(bytes); }
std::string_view ending_of(std::string_view name) { return name.substr(std::min(name.rfind('.'), name.size())); }
std::string_view as_text(const SaveKeeper::Bytes& bytes) { return {reinterpret_cast<const char*>(bytes.data()), bytes.size()}; }

std::string line(const char* what, uint32_t sum, size_t size, const std::string& name) {
    char start[64];
    std::snprintf(start, sizeof start, "%s %08x %zu ", what, unsigned(sum), size);
    return start + name + "\n";
}

// A line for each file, and one for the lines before it.
std::string proof_of(const std::vector<Proven>& files) {
    std::string text = std::string(kHeader) + "\n";
    for (const Proven& each : files) text += line("file", each.sum, each.size, each.name);
    return text + line("end", sum_of(text), files.size(), "files");
}

std::optional<std::vector<Proven>> proven_by(const SaveKeeper::Bytes& proof) {
    const std::string text(as_text(proof));
    std::vector<Proven> files;
    std::istringstream lines(text);
    for (std::string one; std::getline(lines, one);) {
        unsigned sum = 0;
        size_t size = 0;
        int name = 0;
        if (std::sscanf(one.c_str(), "file %8x %zu %n", &sum, &size, &name) == 2 && name) files.push_back({one.substr(size_t(name)), size, sum});
    }
    if (text != proof_of(files)) return {};          // which has the first line, the last and all between
    return files;
}

}  // namespace

bool SaveKeeper::is_there(const std::string& path) {
    uint64_t size = 0;
    return storage_.size(path, &size) != Status::NotFound;
}

// Without a file of ours it is a save that comes from the console: then it is enough that the game can read it.
SaveKeeper::State SaveKeeper::look(const std::string& folder, const std::vector<std::string>& names, bool must_be_proven, Files* out) {
    Bytes proof;
    const Status status = storage_.read(folder + "/" + kProof, &proof);
    bool any = status != Status::NotFound;
    if (any && status != Status::Ok) return State::kDamaged;
    const auto proven = any ? proven_by(proof) : std::nullopt;
    if (any && !proven) return State::kDamaged;
    std::vector<std::string> all;
    if (proven) for (const Proven& each : *proven) all.push_back(each.name);
    else for (const std::string& each : storage_.files(folder)) if (ending_of(each) == ending_of(names.front())) all.push_back(each);
    Files found;
    bool whole = any || !must_be_proven;
    for (const std::string& name : names)
        if (std::find(all.begin(), all.end(), name) == all.end()) {
            whole = false;
            any |= is_there(folder + "/" + name);
        }
    for (size_t i = 0; i < all.size(); ++i) {
        const std::string& name = all[i];
        Bytes bytes;
        const Status answer = storage_.read(folder + "/" + name, &bytes);
        any |= answer != Status::NotFound;
        whole = whole && answer == Status::Ok && reads_(bytes) && (!proven || ((*proven)[i].size == bytes.size() && (*proven)[i].sum == sum_of(as_text(bytes))));
        found.emplace_back(name, std::move(bytes));
    }
    if (!any) return State::kMissing;
    if (!whole) return State::kDamaged;
    if (out) *out = std::move(found);
    return State::kWhole;
}

SaveKeeper::Which SaveKeeper::read(const std::string& folder, const std::vector<std::string>& names, Files* out, bool* damaged) {
    *damaged = false;
    const State last = look(folder, names, false, out);
    if (last == State::kWhole) return Which::kLast;
    *damaged = last == State::kDamaged;
    if (look(folder + kNew, names, true, out) == State::kWhole) return Which::kUnfinished;
    const State before = look(folder + kBeforeIt, names, false, out);
    *damaged |= before == State::kDamaged;
    return before == State::kWhole ? Which::kBefore : Which::kNone;
}

bool SaveKeeper::set_aside(const std::string& folder, const std::string& save) {
    for (int i = 1; i < kMostAside; ++i) {
        const std::string to = save + kAside + std::to_string(i);
        if (storage_.has_folder(to)) continue;
        return storage_.move(folder, to) == Status::Ok;
    }
    return false;
}

// Only what has our file is ours to delete; anything else is set aside.
bool SaveKeeper::clear(const std::string& folder, const std::string& save) {
    if (!storage_.has_folder(folder)) return true;
    if (!is_there(folder + "/" + kProof)) return set_aside(folder, save);
    return storage_.remove_folder(folder, kProof) == Status::Ok;
}

void SaveKeeper::move_back(const Moves& moved) {
    for (auto it = moved.rbegin(); it != moved.rend(); ++it) storage_.move(it->second, it->first);
}

// The one that is moved last, the newest, gets the plain name. Until then it stays where it is, so the file keeps its game.
bool SaveKeeper::set_all_aside(const std::string& save, bool with_new, Moves* moved) {
    std::vector<std::string> endings;
    for (const std::string ending : {kBeforeIt, kNew, ""})
        if ((with_new || ending != kNew) && storage_.has_folder(save + ending)) endings.push_back(ending);
    for (int i = 1; i < kMostAside; ++i) {
        const std::string to = save + kErased + std::to_string(i);
        if (storage_.has_folder(to) || storage_.has_folder(to + kBeforeIt) || storage_.has_folder(to + kNew)) continue;
        for (size_t n = 0; n < endings.size(); ++n) {
            const std::string from = save + endings[n], its = n + 1 == endings.size() ? to : to + endings[n];
            if (storage_.move(from, its) != Status::Ok) return move_back(*moved), moved->clear(), false;
            moved->emplace_back(from, its);
        }
        return true;
    }
    return false;
}

bool SaveKeeper::erase(const std::string& folder) {
    Moves moved;
    return set_all_aside(folder, true, &moved);
}

bool SaveKeeper::write(const std::string& folder, const Files& files, bool sets_aside, bool is_copy) {
    std::vector<std::string> names;
    for (const auto& each : files) names.push_back(each.first);
    const std::string fresh = folder + kNew, before = folder + kBeforeIt;

    State last = look(folder, names, false, nullptr);
    const bool was_cut_off = last != State::kWhole && look(fresh, names, true, nullptr) == State::kWhole;   // a write that stopped before its last step
    const bool is_no_save = last == State::kDamaged || (last == State::kMissing && storage_.has_folder(folder));
    if (is_no_save && (!sets_aside || was_cut_off)) {   // else it goes with the rest, below
        if (!set_aside(folder, folder)) return false;
        last = State::kMissing;
    }
    if (was_cut_off) {
        if (storage_.move(fresh, folder) != Status::Ok) return false;
        last = State::kWhole;
    }
    if (!clear(fresh, folder)) return false;

    // Ours first, so that whatever is there of the others is known as ours.
    std::vector<Proven> proven;
    for (const auto& [name, bytes] : files) proven.push_back({name, bytes.size(), sum_of(as_text(bytes))});
    const std::string proof = proof_of(proven);
    if (storage_.write(fresh + "/" + kProof, reinterpret_cast<const uint8_t*>(proof.data()), proof.size()) != Status::Ok) return false;
    for (const auto& [name, bytes] : files)
        if (storage_.write(fresh + "/" + name, bytes.data(), bytes.size()) != Status::Ok) return false;
    Files again;
    if (look(fresh, names, true, &again) != State::kWhole || again != files) return false;

    if (sets_aside) {
        Moves moved;
        if (set_all_aside(folder, false, &moved)) {
            if (storage_.move(fresh, folder) == Status::Ok) return true;
            move_back(moved);
        }
        if (is_copy) storage_.remove_folder(fresh, kProof);
        return false;
    }
    if (last == State::kWhole && (!clear(before, folder) || storage_.move(folder, before) != Status::Ok)) return false;
    return storage_.move(fresh, folder) == Status::Ok;
}

}  // namespace msr::file
