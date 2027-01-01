#include "app/told_in_box.h"

#include <SDL3/SDL.h>

namespace msr {
namespace {

std::string environment(const char* name) {
    const char* const value = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), name);
    return value ? value : "";
}

}  // namespace

std::function<void(const std::string&, const std::string&)>& box_opener() {
    static std::function<void(const std::string&, const std::string&)> open = [](const std::string& title, const std::string& text) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), text.c_str(), nullptr);
    };
    return open;
}

void tell_in_box(const std::string& title, const std::string& text) {
    const std::string driver = environment("SDL_VIDEO_DRIVER");
    if (!environment("MSR_NO_USER_FOLDERS").empty() || driver == "dummy" || driver == "offscreen") return;
    box_opener()(title, text);
}

}  // namespace msr
