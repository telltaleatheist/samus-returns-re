// What drawing starts with, made when the game starts and given back at its end. docs/graphics.md, "The start".
#pragma once

namespace msr::file {
class Registry;
}
namespace msr::resource {
class ResourceManager;
}

namespace msr::game {

struct Drawer;

void start_drawer(Drawer& drawer, file::Registry& devices, resource::ResourceManager& resources);   // @ 0x0013E8CC
void end_drawer(Drawer& drawer);                                                                    // 0x0013E660, 0x00156000
void make_home_sign(Drawer& drawer, resource::ResourceManager& resources);                          // @ 0x00155D84

}  // namespace msr::game
