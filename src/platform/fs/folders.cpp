#include "platform/fs/folders.h"

#include <SDL3/SDL.h>

namespace msr {
namespace {

std::string environment(const char* name) {
    const char* value = SDL_getenv(name);
    return value ? value : "";
}

}  // namespace

bool find_write_folder(const std::string& asked, std::string* out, Message* why) {
    std::string folder = asked.empty() ? environment("MSR_WRITE_DIR") : asked;
    if (!folder.empty()) {
        if (!SDL_CreateDirectory(folder.c_str())) {
            *why = {"folder.not_made", {{"folder", folder}, {"detail", SDL_GetError()}}};
            return false;
        }
        if (folder.back() != '/' && folder.back() != '\\')
            folder += '/';
        *out = folder;
        return true;
    }
    if (!environment("MSR_NO_USER_FOLDERS").empty()) {
        *why = {"folder.user_forbidden", {}};
        return false;
    }
    char* user = SDL_GetPrefPath(nullptr, "MSR");   // makes it too
    if (!user) {
        *why = {"folder.not_made", {{"folder", "MSR"}, {"detail", SDL_GetError()}}};
        return false;
    }
    *out = user;
    SDL_free(user);
    return true;
}

}  // namespace msr
