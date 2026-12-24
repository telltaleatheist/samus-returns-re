// The two places the game's files live in: the player's dump, only read, and their own folder. docs/packs.md, "The seam".
#pragma once
#include <memory>
#include <string>

#include "game/file/storage.h"

namespace msr {

// The RomFS of the dump at `path` (UTF-8). Null with the reader's reason in `why` when it can't be opened. Writing to it
// fails.
std::unique_ptr<file::Storage> open_dump_files(const std::string& path, std::string* why);

// The folder `folder` (UTF-8, ending with a separator), made when something is first written. A path that would leave
// it, or name a drive, isn't found and isn't written.
std::unique_ptr<file::Storage> open_save_files(const std::string& folder);

}  // namespace msr
