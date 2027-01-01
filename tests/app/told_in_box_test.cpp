// When the system's message window opens, without opening one: a stand-in counts.
#include <SDL3/SDL.h>

#include <cstdio>
#include <string>

#include "app/told_in_box.h"

int main(int, char**) {
    std::string opened;
    msr::box_opener() = [&](const std::string& title, const std::string& text) { opened += title + ":" + text + ";"; };
    SDL_Environment* const environment = SDL_GetEnvironment();
    const struct {
        const char* name;
        const char* value;
        bool opens;
    } cases[] = {{nullptr, nullptr, true}, {"MSR_NO_USER_FOLDERS", "1", false}, {"SDL_VIDEO_DRIVER", "dummy", false}, {"SDL_VIDEO_DRIVER", "offscreen", false}, {"SDL_VIDEO_DRIVER", "x11", true}};
    int failures = 0;
    for (const auto& c : cases) {
        for (const char* const each : {"MSR_NO_USER_FOLDERS", "SDL_VIDEO_DRIVER"}) SDL_UnsetEnvironmentVariable(environment, each);
        if (c.name) SDL_SetEnvironmentVariable(environment, c.name, c.value, true);
        opened.clear();
        msr::tell_in_box("title", "text");
        if (opened != (c.opens ? "title:text;" : "")) ++failures, std::printf("with %s=%s: \"%s\"\n", c.name ? c.name : "nothing", c.value ? c.value : "", opened.c_str());
    }
    std::printf("%zu cases, %d wrong\n", std::size(cases), failures);
    return failures ? 1 : 0;
}
