#include "platform/fs/whole_file.h"

#include <SDL3/SDL.h>

namespace msr {

bool try_for_a_moment(const std::function<bool()>& it) {
    if (it()) return true;
#ifdef _WIN32
    for (const uint32_t wait : {5u, 10u, 20u, 40u, 80u, 160u}) {
        SDL_Delay(wait);
        if (it()) return true;
    }
#endif
    return false;
}

bool read_whole_file(const std::string& path, std::vector<uint8_t>* out) {
    size_t size = 0;
    void* data = nullptr;
    SDL_PathInfo info;
    if (!try_for_a_moment([&] { return (data = SDL_LoadFile(path.c_str(), &size)) || !SDL_GetPathInfo(path.c_str(), &info); }) || !data)
        return false;
    out->assign(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
    SDL_free(data);
    return true;
}

bool write_whole_file(const std::string& path, const void* data, size_t size) {
    const std::string fresh = path + ".new";
    SDL_IOStream* file = SDL_IOFromFile(fresh.c_str(), "wb");
    if (!file)
        return false;
    bool good = SDL_WriteIO(file, data, size) == size;
    good = good && SDL_FlushIO(file);
    good = SDL_CloseIO(file) && good;   // closed either way
    if (good && try_for_a_moment([&] { return SDL_RenamePath(fresh.c_str(), path.c_str()); }))
        return true;
    try_for_a_moment([&] { return SDL_RemovePath(fresh.c_str()); });
    return false;
}

}  // namespace msr
