// The sound device through SDL, with SDL's dummy driver, which takes samples at the right speed and plays nothing: how much waits, and that running dry is told. And without
// any driver: none is there, and it says why.
#include <SDL3/SDL.h>

#include <cstdio>
#include <string>
#include <vector>

#include "platform/audio/sound_output.h"

using namespace msr::audio;

static int failed = 0;
static void check(bool ok, const char* what) {
    if (!ok) std::printf("FAIL: %s\n", what), ++failed;
}

int main() {
    std::string why;
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "nothing of that name", SDL_HINT_OVERRIDE);
    check(!open_sound_device(&why) && !why.empty(), "without a driver there is no device, and a reason");
    std::printf("no driver: %s\n", why.c_str());

    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    why.clear();
    const auto device = open_sound_device(&why);
    if (!device) return std::printf("FAIL: SDL's dummy doesn't open: %s\n", why.c_str()), 1;
    device->ran_dry();
    Mixer mixer;
    StepSound sound(mixer, device.get(), 200, 30);   // far ahead, so that a busy computer doesn't fail this
    sound.step();
    const uint32_t first = device->waiting();
    check(first > 0 && first < 6546 + kFramePairs, "what was mixed waits");
    SDL_Delay(80);
    check(device->waiting() < first, "and is taken as time passes");
    SDL_Delay(500);
    check(device->waiting() < 16 && device->ran_dry() && !device->ran_dry(), "after a long step it has run dry, and says so once");   // a few stay behind for SDL's change of speed
    sound.step();
    check(device->waiting() > 0 && device->waiting() < 6546 + kFramePairs, "then it gets no more than before");
    std::printf("%d failed\n", failed);
    return failed != 0;
}
