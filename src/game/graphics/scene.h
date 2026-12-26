// The scene: its five passes, what draws each, and the order they are drawn in. docs/scene.md.
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/graphics/item_drawer.h"
#include "game/graphics/scene_objects.h"

namespace msr::game {

class LightInPass;

// Finds the objects of a world that the camera sees. vtable 0x006E8778
class ItemGatherer {
 public:
    static constexpr uint32_t k3dsSize = 0x08;

    virtual ~ItemGatherer() = default;                  // +0x00, +0x04
    virtual void start() {}                             // +0x08 @ 0x005827F0
    virtual void stop() {}                              // +0x0C @ 0x005827EC
    virtual void set_camera(const SceneCamera* camera) { m_camera = camera; }   // +0x10 @ 0x00582A40
    virtual void gather(PassObjects& objects, List<DrawnItem*>& items, bool as_before);   // +0x14 @ 0x005827F4; as before: what it saw last

    const SceneCamera* m_camera = nullptr;   // +0x04
};

// How a pass turns its objects into items and draws them.
class PassKind {
 public:
    static constexpr uint32_t k3dsSize = 0x04;

    virtual ~PassKind() = default;                            // +0x00, +0x04
    virtual void start() = 0;                                 // +0x08
    virtual void stop() = 0;                                  // +0x0C
    virtual void set_camera(const SceneCamera* camera) = 0;   // +0x10
    virtual void draw(PassObjects* objects, const PassLook& look, bool only_seen, bool m141) = 0;   // +0x14
    virtual bool is_world() const = 0;                        // +0x1C
    virtual uint32_t screen() const = 0;                      // +0x20, 1: the touch screen
    virtual WorldItemDrawer* world_drawer() { return nullptr; }   // for the original's +0x24 to +0x38
};

// Every object, in order: the menus and the HUD. vtable 0x006E8798
class FlatKind : public PassKind {
 public:
    static constexpr uint32_t k3dsSize = 0x10;

    explicit FlatKind(uint32_t screen);                 // @ 0x0013E014
    ~FlatKind() override;                               // @ 0x00582B9C
    void start() override { m_drawer->start(); }        // @ 0x00582B74
    void stop() override { m_drawer->stop(); }          // @ 0x00582A5C
    void set_camera(const SceneCamera* camera) override { m_camera = camera; }   // @ 0x00582B94
    void draw(PassObjects* objects, const PassLook& look, bool only_seen, bool m141) override;   // @ 0x00582A6C
    bool is_world() const override { return false; }    // @ 0x00582A4C
    uint32_t screen() const override { return m_screen; }   // @ 0x00582A54

    const SceneCamera* m_camera = nullptr;   // +0x04
    ItemDrawer* m_drawer;                    // +0x08
    uint32_t m_screen;                       // +0x0C
};

// The same with another drawer, over the finished picture. vtable 0x006E8820
class OverlayKind : public PassKind {
 public:
    static constexpr uint32_t k3dsSize = 0x10;

    explicit OverlayKind(uint32_t screen);              // @ 0x0013E0D4
    ~OverlayKind() override;                            // @ 0x00583078
    void start() override { m_drawer->start(); }        // @ 0x00583050
    void stop() override { m_drawer->stop(); }          // @ 0x00582F38
    void set_camera(const SceneCamera* camera) override { m_camera = camera; }   // @ 0x00583070
    void draw(PassObjects* objects, const PassLook& look, bool only_seen, bool m141) override;   // @ 0x00582F48
    bool is_world() const override { return false; }    // @ 0x00582F28
    uint32_t screen() const override { return m_screen; }   // @ 0x00582F30

    const SceneCamera* m_camera = nullptr;   // +0x04
    ItemDrawer* m_drawer;                    // +0x08
    uint32_t m_screen;                       // +0x0C
};

// Models. vtable 0x006E87DC
class WorldKind : public PassKind {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;

    explicit WorldKind(uint32_t screen);                // @ 0x0013E054
    ~WorldKind() override;                              // @ 0x00582E50
    WorldItemDrawer* world_drawer() override { return m_drawer->world_drawer(); }
    void start() override;                              // @ 0x00582DEC
    void stop() override;                               // @ 0x00582C10
    void set_camera(const SceneCamera* camera) override { m_camera = camera; }   // @ 0x00582E28
    void draw(PassObjects* objects, const PassLook& look, bool only_seen, bool m141) override;   // @ 0x00582C3C
    bool is_world() const override { return true; }     // @ 0x00582BF0
    uint32_t screen() const override { return m_screen; }   // @ 0x00582C08

    const SceneCamera* m_camera = nullptr;   // +0x04
    ItemGatherer* m_gatherer;                // +0x08
    uint32_t m_screen;                       // +0x0C
    ItemDrawer* m_drawer;                    // +0x10
    List<DrawnItem*> m_items;                // +0x14, what the camera saw last
};

struct ScenePass {
    static constexpr uint32_t k3dsSize = 0x8C;

    ScenePass(uint32_t number, PassKind* kind, uint32_t room);   // @ 0x0013D6CC
    ~ScenePass() { delete_layer(); }
    ScenePass(const ScenePass&) = delete;
    ScenePass& operator=(const ScenePass&) = delete;

    void begin();                            // @ 0x00154DE4
    void step(float delta);                  // @ 0x00154E34
    void draw();                             // @ 0x00154D9C
    void set_only_seen(bool on);             // @ 0x0013D678

    void set_camera(SceneCamera* camera);    // @ 0x00173764, null: the pass shows nothing
    void add(PassObject* object);            // 0x001554D8
    void remove(PassObject* object);         // 0x00173FF0
    void set_layer(SceneLayer* layer);       // @ 0x0019592C, which gets the pass's things; the last one gives them back
    void new_layer();                        // 0x00195EA4, empty; what a level puts in the world's is in world/scenery.h
    void leave_out(bool out);                // all but its first object. @ 0x001D4380
    void delete_layer();                     // @ 0x00173608, with the things that are only the layer's

    uint32_t m_number;                       // +0x00
    SceneCamera* m_camera = nullptr;         // +0x04
    uint32_t m8 = 0;                         // +0x08
    PassKind* m_kind;                        // +0x0C
    PassObject* m_first_object = nullptr;    // +0x10
    PassObject* m_second_object = nullptr;   // +0x14
    SceneLayer* m_layer = nullptr;           // +0x18, null: the pass shows nothing
    List<PassObject*> m_objects{0x200, 0x20};   // +0x1C, those every new layer gets (0x0019592C)
    PassView m_view;                         // +0x34
    uint32_t m_is_world;                     // +0x4C
    uint32_t m_room;                         // +0x50, how many objects; nothing ported reads it
    float m_aspect;                          // +0x54, the long side by the short one
    float m_aspect_inverse;                  // +0x58
    float m_clear_color[3] = {};             // +0x5C
    float m_clear_depth = 1.0f;              // +0x68
    List<void*> m6C;                         // +0x6C
    bool m_only_seen = true;                 // +0x84, draws only what the camera sees; the layer has it too
    bool m_draws = true;                     // +0x85
    bool m_steps = true;                     // +0x86
    bool m_clears_color = false;             // +0x87
    bool m_clears_depth = true;              // +0x88
};

// The passes by number.
enum PassNumber : uint32_t { kPassWorld, kPassTouch, kPassTop, kPassOverlayTop, kPassOverlayTouch, kPassCount };

struct Scene {
    static constexpr uint32_t k3dsSize = 0x4C;

    Scene();                                 // @ 0x0012AF00
    ~Scene();
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    // What draws the passes, and the world's own light, which is off. 0x0012AAB4, less what draws the overlays while the game loads (0x0013DE88)
    void start();
    void set_own_light(bool on);             // 0x001B7478
    bool own_light_is_on() const;            // 0x001ED170

    void begin();                            // @ 0x0013DB6C, every pass
    void step(float delta);                  // @ 0x0013DCE8, those shown
    void draw();                             // @ 0x0013D97C
    // By number, nothing past the last. Ours tells no caller which it was.
    void set_clear_color(uint32_t pass, float r, float g, float b);   // 0x0012A7C4

    // The size of a pass's part of the screen; false past the last. 0x0017AC0C
    bool size_of(uint32_t pass, int32_t& width, int32_t& height) const;

    List<ScenePass*> m_passes;               // +0x00
    List<ScenePass*> m_shown;                // +0x18, in the order they are drawn: world, top screen, touch screen
    LightInPass* m_own_light = nullptr;      // +0x30, null before start()
    PassKind* m_overlay_top;                 // +0x34
    PassKind* m_overlay_touch;               // +0x38
    PassKind* m_flat_top;                    // +0x3C
    PassKind* m_flat_touch;                  // +0x40
    PassKind* m_world;                       // +0x44
    void* m_callback = nullptr;              // +0x48, set by 0x0012BA70
};

// Which of m_shown a draw goes through. The first draw of the program settles the last one, and it stays.
struct ShownRange {
    Scene* m_scene;                          // +0x04
    uint32_t m_last_is_made;                 // +0x08
    uint32_t m_first;                        // +0x0C
    uint32_t m_last;                         // +0x10
};
extern ShownRange g_shown;                   // @ 0x0070BFD8

extern DrawnItem* g_pass_items[0x400];       // @ 0x0077603C, those of the pass being drawn, unless it is a world that only draws what it sees

// @ 0x001740C4. A layer's part of a pass's draw.
void draw_layer(SceneLayer& layer, PassKind* kind, const PassLook& look);

}  // namespace msr::game
