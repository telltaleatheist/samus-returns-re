#include "game/graphics/item_drawer.h"

namespace msr::game {

namespace {

class QuietItemDrawer : public ItemDrawer {
    void draw(const PassLook&, const CameraView*, DrawnItem* const*, uint32_t) override {}
};

}  // namespace

void FlatItemDrawer::draw(const PassLook&, const CameraView*, DrawnItem* const*, uint32_t) {}

ItemDrawer* make_item_drawer(uint32_t screen, bool world, bool overlay) {
    if (world || overlay)
        return new QuietItemDrawer;
    return new FlatItemDrawer(screen);
}

}  // namespace msr::game
