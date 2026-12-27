// Where the rom and savedata devices keep their files: the inside of the original's one class over the 3DS's file
// service. docs/packs.md, "The seam".
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace msr::file {

// What the original's file functions answer.
enum class Status : uint32_t {
    Ok = 0,
    NotFound = 1,        // also what a device that has nothing to say answers, so the next one is asked
    NoSize = 4,          // a size that can't be read; also any failed write
    Failed = 0x7FFFFFFF,
};

// Paths are the game's own: '/' between parts, no device in front.
class Storage {
 public:
    virtual ~Storage() = default;
    virtual Status read(const std::string& path, std::vector<uint8_t>* out) = 0;        // 0x520B3C
    virtual Status size(const std::string& path, uint64_t* out) = 0;                    // 0x52008C
    // The names of the files right in a folder, in the order it holds them.
    virtual std::vector<std::string> files(const std::string& /*folder*/) { return {}; }
    virtual Status write(const std::string& path, const uint8_t* data, size_t size) = 0;   // 0x520E0C
    // Ours, for the saves (save_keeper.h). A folder's new name must be free. Removed are a folder's files, `last` as the last, and the folder.
    virtual bool has_folder(const std::string& /*folder*/) { return false; }
    virtual Status move(const std::string& /*folder*/, const std::string& /*to*/) { return Status::NoSize; }
    virtual Status remove_folder(const std::string& /*folder*/, const std::string& /*last*/) { return Status::NoSize; }
};

}  // namespace msr::file
