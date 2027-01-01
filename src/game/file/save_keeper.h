// Keeps a player's saves whole: the game's own files, a file of ours beside them that proves them, and the save before. docs/saves.md.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "game/file/storage.h"

namespace msr::file {

class SaveKeeper {
 public:
    using Bytes = std::vector<uint8_t>;
    using Files = std::vector<std::pair<std::string, Bytes>>;      // by their names in the save's folder
    using Reads = std::function<bool(const Bytes&)>;               // whether the game can read such a file
    enum class Which { kNone, kLast, kUnfinished, kBefore };       // kUnfinished: whole, but not yet put in its place

    static constexpr const char* kProof = "check.txt";

    SaveKeeper(Storage& storage, Reads reads) : storage_(storage), reads_(std::move(reads)) {}

    // Writes them beside the save in `folder`, reads them back, and only then puts them in its place; that one becomes the one before.
    // False when any of it fails: then what could be read still can.
    // `sets_aside`: what was there is another game's, and is set aside with its .before, for good.
    // `is_copy`: of another save, so when it can't take its place nothing of it is left to be read.
    bool write(const std::string& folder, const Files& files, bool sets_aside = false, bool is_copy = false);
    // Whether the save in `folder` has no file of ours, so that only `reads` can tell if it is whole.
    bool must_be_read(const std::string& folder) { return storage_.has_folder(folder) && !is_there(folder + "/" + kProof); }
    // Sets aside all that is there of a save, for good. False: something couldn't be moved, and it is as it was.
    bool erase(const std::string& folder);
    // All files of the newest save that is whole and has `names`, which share an ending. Changes nothing in the storage. `damaged`: a newer one was passed over.
    Which read(const std::string& folder, const std::vector<std::string>& names, Files* out, bool* damaged);

 private:
    enum class State { kMissing, kDamaged, kWhole };
    State look(const std::string& folder, const std::vector<std::string>& names, bool must_be_proven, Files* out);
    bool is_there(const std::string& path);
    bool set_aside(const std::string& folder, const std::string& save);
    bool clear(const std::string& folder, const std::string& save);
    // All that is there of a save, the last one last. `moved`: from where to where. False: a move failed, and it is as it was.
    using Moves = std::vector<std::pair<std::string, std::string>>;
    bool set_all_aside(const std::string& save, bool with_new, Moves* moved);
    void move_back(const Moves& moved);

    Storage& storage_;
    Reads reads_;
};

}  // namespace msr::file
