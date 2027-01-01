#include "platform/fs/storages.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "platform/fs/whole_file.h"
#include "rekit/ds_dump.h"

namespace msr {
namespace {

using file::Status;

class DumpFiles : public file::Storage {
 public:
    bool open(const std::string& path, std::string* why) { return dump_.open(path, why); }
    Status read(const std::string& path, std::vector<uint8_t>* out) override {
        const rekit::ds::Dump::File* f = find(path);
        if (!f)
            return Status::NotFound;
        std::vector<uint8_t> data(f->size);
        if (!dump_.read(*f, 0, data.size(), data.data()))
            return Status::Failed;
        *out = std::move(data);
        return Status::Ok;
    }
    Status size(const std::string& path, uint64_t* out) override {
        const rekit::ds::Dump::File* f = find(path);
        if (!f)
            return Status::NotFound;
        *out = f->size;
        return Status::Ok;
    }
    std::vector<std::string> files(const std::string& folder) override {
        const std::string whole = "romfs/" + folder + "/";
        std::vector<std::string> names;
        for (const rekit::ds::Dump::File& f : dump_.files())
            if (f.path.starts_with(whole) && f.path.find('/', whole.size()) == std::string::npos)
                names.push_back(f.path.substr(whole.size()));
        return names;
    }
    Status write(const std::string&, const uint8_t*, size_t) override { return Status::NoSize; }

 private:
    // The kit finds a name in any case; the console's file system only in its own.
    const rekit::ds::Dump::File* find(const std::string& path) const {
        const std::string whole = "romfs/" + path;
        const rekit::ds::Dump::File* f = dump_.find(whole);
        return f && f->path == whole ? f : nullptr;
    }
    rekit::ds::Dump dump_;
};

// Only plain names between '/': no "..", no '\' and no ':', which Windows reads as a parent, a separator and a drive.
bool stays_inside(const std::string& path) {
    if (path.empty() || path.find_first_of("\\:") != std::string::npos)
        return false;
    for (size_t at = 0; at <= path.size();) {
        const size_t end = std::min(path.find('/', at), path.size());
        const std::string part = path.substr(at, end - at);
        if (part.empty() || part == "." || part == "..")
            return false;
        at = end + 1;
    }
    return true;
}

class SaveFiles : public file::Storage {
 public:
    explicit SaveFiles(const std::string& folder) : folder_(folder) {}
    Status read(const std::string& path, std::vector<uint8_t>* out) override {
        if (!is_file(path))
            return Status::NotFound;
        return read_whole_file(folder_ + path, out) ? Status::Ok : Status::Failed;
    }
    Status size(const std::string& path, uint64_t* out) override {
        SDL_PathInfo info;
        if (!is_file(path, &info))
            return Status::NotFound;
        *out = info.size;
        return Status::Ok;
    }
    Status write(const std::string& path, const uint8_t* data, size_t size) override {
        if (!stays_inside(path))
            return Status::NoSize;
        const std::string whole = folder_ + path;
        // 0x520E0C makes the folder first; a folder that can't be made is the other error (0x52030C).
        if (!SDL_CreateDirectory(whole.substr(0, whole.find_last_of('/')).c_str()))
            return Status::Failed;
        return write_whole_file(whole, data, size) ? Status::Ok : Status::NoSize;
    }
    std::vector<std::string> files(const std::string& folder) override {
        std::vector<std::string> names;
        if (!stays_inside(folder))
            return names;
        const auto note = [](void* to, const char* in, const char* name) {
            SDL_PathInfo info;
            if (SDL_GetPathInfo((std::string(in) + name).c_str(), &info) && info.type == SDL_PATHTYPE_FILE)
                static_cast<std::vector<std::string>*>(to)->push_back(name);
            return SDL_ENUM_CONTINUE;
        };
        SDL_EnumerateDirectory((folder_ + folder).c_str(), note, &names);
        std::sort(names.begin(), names.end());
        return names;
    }
    bool has_folder(const std::string& folder) override {
        SDL_PathInfo info;
        return stays_inside(folder) && SDL_GetPathInfo((folder_ + folder).c_str(), &info);   // a file of that name is in the way as well
    }
    Status move(const std::string& folder, const std::string& to) override {
        if (!stays_inside(folder) || !stays_inside(to) || has_folder(to))
            return Status::NoSize;
        return try_for_a_moment([&] { return SDL_RenamePath((folder_ + folder).c_str(), (folder_ + to).c_str()); }) ? Status::Ok : Status::NoSize;
    }
    // A folder inside it stays, and so does the folder then.
    Status remove_folder(const std::string& folder, const std::string& last) override {
        if (!stays_inside(folder))
            return Status::NoSize;
        const std::string whole = folder_ + folder + "/";
        std::vector<std::string> names;
        const auto note = [](void* to, const char*, const char* name) {
            static_cast<std::vector<std::string>*>(to)->push_back(name);
            return SDL_ENUM_CONTINUE;
        };
        if (!SDL_EnumerateDirectory(whole.c_str(), note, &names))
            return Status::NoSize;
        std::erase(names, last);
        names.push_back(last);
        for (const std::string& name : names) {
            SDL_PathInfo info;
            if (SDL_GetPathInfo((whole + name).c_str(), &info) && (info.type != SDL_PATHTYPE_FILE || !try_for_a_moment([&] { return SDL_RemovePath((whole + name).c_str()); })))
                return Status::NoSize;
        }
        return try_for_a_moment([&] { return SDL_RemovePath(whole.substr(0, whole.size() - 1).c_str()); }) ? Status::Ok : Status::NoSize;
    }

 private:
    bool is_file(const std::string& path, SDL_PathInfo* info = nullptr) const {
        SDL_PathInfo found;
        if (!stays_inside(path) || !SDL_GetPathInfo((folder_ + path).c_str(), &found) || found.type != SDL_PATHTYPE_FILE)
            return false;
        if (info)
            *info = found;
        return true;
    }
    std::string folder_;
};

}  // namespace

std::unique_ptr<file::Storage> open_dump_files(const std::string& path, std::string* why) {
    auto files = std::make_unique<DumpFiles>();
    return files->open(path, why) ? std::move(files) : nullptr;
}

std::unique_ptr<file::Storage> open_save_files(const std::string& folder) { return std::make_unique<SaveFiles>(folder); }

}  // namespace msr
