// An actor that is drawn as groups of small pictures, all of the picture pool's: a swarm. How the groups are made, where they are, and how the whole sounds.
// docs/swarms.md.
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "game/graphics/bounds.h"
#include "game/math/vector2.h"
#include "game/sound/sound_id.h"
#include "game/world/component.h"

namespace msr::game {

enum class HitResult : int32_t;
struct Hit;
struct BillboardGroup;                               // billboard_group.h
struct PictureGroup;
struct PictureStrip;
struct PooledPicture;

// vtable 0x006DCCB4
class CCharClassBillboardComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xB8;
    static CClass s_class;   // @ 0x0078DD10
    static void declare(Declare<CCharClassBillboardComponent>& d);   // @ 0x00410748
    const CClass* get_class() const override { return &s_class; }
    // The strips and movements go into the pool's banks. The movements' has the strips' name: the one that the file gives is passed over. @ 0x004100B4
    void read_settings(data::FileReader& from) override;

    int32_t m_groups = 1;                            // +0x30
    float m_group_radius = 10;                       // +0x34
    int32_t m_least = 1;                             // +0x38, pictures in a group, drawn between these two
    int32_t m_most = 1;                              // +0x3C
    float m_radius = 10;                             // +0x40, of one picture, for what hits it
    StringId m_texture{""};                          // +0x44
    int32_t m_columns = 1;                           // +0x48, of the texture
    int32_t m_rows = 1;                              // +0x4C
    Vector3 m_color{1, 1, 1};                        // +0x50
    float m_any_brightness = 0;                      // +0x5C
    Vector3 m_any_color{0, 0, 0};                    // +0x60
    float m_alpha = 1;                               // +0x6C
    float m_any_alpha = 0;                           // +0x70
    StringId m_strip{"relax"};                       // +0x74, that each goes back to
    StringId m_movement{""};                         // +0x78, the same
    float m_movement_factor = 0;                     // +0x7C, nothing reads it
    StringId m_group_movement{""};                   // +0x80
    float m_group_movement_factor = 0;               // +0x84
    bool m_turned = false;                           // +0x88
    StringId m_strips{""};                           // +0x8C, the bank's name
    StringId m_movements{""};                        // +0x90
    StringId m_loop_of_many{""};                     // +0x94, how it sounds while more than this share of all is there
    float m_many = 0.2f;                             // +0x98
    StringId m_loop_of_few{""};                      // +0x9C
    float m_loop_near = 500;                         // +0xA0
    float m_loop_far = 1500;                         // +0xA4
    StringId m_impact{""};                           // +0xA8, before a number and ".wav"
    int32_t m_impacts = 4;                           // +0xAC
    float m_impact_near = 500;                       // +0xB0
    float m_impact_far = 2000;                       // +0xB4
};

// vtable 0x006D30F8
class CBillboardComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xB0;
    static CClass s_class;   // @ 0x0078DB6C
    static void declare(Declare<CBillboardComponent>&) {}            // @ 0x00356D30
    const CClass* get_class() const override { return &s_class; }

    CBillboardComponent();                                           // @ 0x00356820
    ~CBillboardComponent() override;                                 // @ 0x0035763C
    // Makes the pictures, and a collider for each group. @ 0x00356960
    void pre_begin_play() override;
    void renew() override;                                           // @ 0x003568CC
    void put_away() override;                                        // @ 0x00356C54
    // Each group gets its pictures. They are added to those that it has, so one that is turned on twice has some of them twice. @ 0x00357130
    void turned_on() override;
    void turned_off() override;                                      // @ 0x00356024
    void step(float delta) override;                                 // @ 0x0035703C
    bool is_out_of_view() const override;                            // @ 0x001BBDF0

    const CCharClassBillboardComponent* own() const;
    BillboardGroup* group(int32_t which);                            // or null
    HitResult hit(int32_t which, Hit& hit);                          // that group. @ 0x00356E74
    // For each group a movement out of the third list, and what BillboardGroup::begin does. @ 0x00356D34
    void begin(const std::vector<StringId>& group_movements, const std::vector<StringId>& strips, const std::vector<StringId>& movements);

    int32_t m_pool_group = -1;                       // +0x34
    std::vector<BillboardGroup> m_groups;            // +0x38, an array there
    std::function<bool(PooledPicture& picture, const PictureStrip& strip)> m_strip_ended;   // +0x3C, asked for each picture (0x00356FFC)
    // +0x44 not kept, 16 bytes: the same for the end of a movement, of a picture (0x0035701C) or a group (0x00356FE0, 0x00382224), which nothing ported asks for
    std::function<HitResult(BillboardGroup& group, Hit& hit)> m_hit;   // +0x54
    sound::SoundId m_loop = 0;                       // +0x5C
    uint32_t m_shown_before = 0;                     // +0x64, how many there were in the step before
    Vector2 m_least{0, 0};                           // +0x68, a box around all that are shown
    Vector2 m_most{0, 0};                            // +0x70
    Bounds m_bounds;                                 // +0x78, and a circle around the box

 private:
    PictureGroup* pictures() const;
    void find_bounds(uint32_t* shown, uint32_t* all);                // this and the next are 0x003560D4
    void sound(uint32_t shown, uint32_t all, const CEntity& player);
};

// One of the entity's parts, found by that name, or null.
CBillboardComponent* billboards_of(const CEntity& entity);

}  // namespace msr::game
