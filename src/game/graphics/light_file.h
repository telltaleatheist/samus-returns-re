// A light of a file (MLTG) in a pass, and what the file moves of it. docs/scenery.md, "The lights".
#pragma once

namespace msr::resource {
struct FileLight;
}

namespace msr::game {

class LightInPass;

// `from` must stay as long as the light does. In 0x001B749C, with 0x00585718, 0x005571FC
void show_light(LightInPass& light, const resource::FileLight& from);

}  // namespace msr::game
