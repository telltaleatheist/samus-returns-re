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
    bool write(const std::string& folder, const Files& files);
    // All files of the newest save that is whole and has `names`, which share an ending. Changes nothing in the storage. `damaged`: a newer one was passed over.
    Which read(const std::string& folder, const std::vector<std::string>& names, Files* out, bool* damaged);

 private:
    enum class State { kMissing, kDamaged, kWhole };
    State look(const std::string& folder, const std::vector<std::string>& names, bool must_be_proven, Files* out);
    bool is_there(const std::string& path);
    bool set_aside(const std::string& folder, const std::string& save);
    bool clear(const std::string& folder, const std::string& save);

    Storage& storage_;
    Reads reads_;
};

}  // namespace msr::file
