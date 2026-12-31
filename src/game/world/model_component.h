// An entity's model: loaded from the file that its actor file names, put in the scene's world, and taken along with it. docs/entities.md, "The model".
#pragma once
#include <cstdint>
#include <memory>

#include "game/world/component.h"

namespace msr { class NamedValues; }

namespace msr::game {

struct HeldModel;

// vtable 0x006D7314
class CModelUpdaterComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x2E4;
    static CClass s_class;   // @ 0x0079B45C
    static void declare(Declare<CModelUpdaterComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CModelUpdaterComponent() = default;                              // @ 0x003ABB00
    ~CModelUpdaterComponent() override { let_go(); }                 // @ 0x003ABD2C

    void pre_begin_play() override;                                  // its settings' two offsets. @ 0x003A8248
    void renew() override { pre_begin_play(); }                      // @ 0x003A8318
    void step(float delta) override;                                 // @ 0x003AAE4C
    void turned_on() override;                                       // into the scene. @ 0x003AB620
    void turned_off() override;                                      // and out of it. @ 0x003A81A0
    int32_t call(FunctionCall& given) override;                      // @ 0x003AB674
    void put_away() override;                                        // its materials' colors are its file's again. @ 0x003A8358
    void set_visible(bool visible) override;                         // @ 0x003A81E0
    // What an action sets off: parts that are shown or not, colors of materials, whether it can be out of view. vtable +0x74. @ 0x003A8B74
    void happened(int16_t kind, NamedValues& with);
    void placed(const Vector3& at) override;
    void turned(const Vector3& angles) override;
    bool is_out_of_view() const override;
    DrawnModel* drawn_model() override;                              // null without a model

    // The model of that file in place of the one it has. What its textures lack is looked for by the second file too. False: none, or one that
    // is still in use. @ 0x003AB2AC
    bool load(const char* file, const char* second);
    void show_part(const StringId& name, bool shown);                // @ 0x003A8288, 0x003AB26C, 0x003AB28C
    int32_t pass() const { return m_pass < 0 ? 0 : m_pass; }         // the one that it is drawn in. @ 0x005BC410
    // It trembles by so much to every side, ten times a second, until the seconds are over. @ 0x003A8388
    void shake(float seconds, float most) { m_shakes_for = seconds, m_shakes_by = most, m_since_shake = 0; }

    // By name, from scripts and files.
    void set_mesh_visible(const char* mesh, bool visible);           // @ 0x003A82A4
    void set_place_offset(float x, float y, float z);                // @ 0x003A880C
    void set_angle_offset(float x, float y, float z);                // @ 0x003A87A0
    void load_by_fusion(const char* file, const char* fusion_file);  // @ 0x003A839C

    // Its model hangs from now on on a joint of another entity's, so far from it and turned so. Left out: that it stays where it is by that joint, which no level asks for. @ 0x003AAC48, 0x003AA630
    void link_to(MemoryStream& given);
    void unlink();                                                   // @ 0x003AADE8, 0x003AAD80

    HeldModel* m_held = nullptr;                     // +0x30
    int32_t m_pass = -1;                             // +0x34, below 0: the world
    float m_floor = 0;                               // +0x38, how far below its middle its joint "DC_Floor" is
    float m_seen_at = 0;                             // +0x3C, the clock's time when it was last in view
    bool m_in_view = false;                          // +0x40, of the camera, at its last step
    bool m_visible = true;                           // +0x41
    float m_shakes_for = -1.0f;                      // +0x44, seconds
    float m_shakes_by = 0;                           // +0x48
    float m_since_shake = 0;                         // +0x4C
    StringId m_root;                                 // +0x50, the joint that its actor file calls the model's root
    Vector3 m_place_offset{0, 0, 0};                 // +0x54
    Vector3 m_angle_offset{0, 0, 0};                 // +0x60
    bool m_turned_around = false;                    // +0x6C; nothing ported sets it
    // +0x70 not kept, 32 bytes: where an action has it look, joints that are pulled
    // What an action's "Material Property Transition" does with the colors of up to three materials while it is there, and what they were before.
    struct ActionColors {
        static constexpr uint32_t k3dsSize = 0x24C;
        bool m_on = false;                           // +0x00
        float m_to[3][4]{};                          // +0x04
        float m_before[3][4]{};                      // +0x34
        StringId m_materials[3]{StringId(""), StringId(""), StringId("")};   // +0x64, +0x104, +0x1A4, texts there
        float m_in = 0;                              // +0x244, seconds
        float m_out = 0;                             // +0x248
    };
    std::unique_ptr<ActionColors> m_action_colors;   // +0x90; ours is made as the first such action comes
    ObjectRef m_hangs_on;                            // +0x2DC, the same part of another entity
    bool m_steps_at_once = false;                    // +0x2E0, its joints are there as soon as it has stepped, not when the scene steps

 protected:
    void stand();                                    // a new model, in its pass and by its entity. In 0x003AB2AC and 0x00402E1C

 private:
    void step_action_colors();                       // @ 0x003A9DF8
    bool load(FunctionCall& given);
    void show_random_part(MemoryStream& given);      // inline at 0x003AB7E8
    void find_floor();                               // inline at 0x003AB2AC
    void let_go();
};

void animate_materials_again(const CEntity& entity);                  // those of its model

// Where it stands: its place, lower by the model's m_floor. @ 0x0019E79C
Vector3 foot_of(const CEntity& entity);

}  // namespace msr::game
