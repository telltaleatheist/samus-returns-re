// A level's scenery in the world's pass: its models, the places of those that stand in many, and the groups that sub-areas turn on and off.
// docs/scenery.md.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "game/graphics/held_model.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/light_in_pass.h"
#include "game/graphics/scene_objects.h"
#include "game/world/scenery_file.h"

namespace msr::resource {
class Resource;
}

namespace msr::game {

struct LoadedAnimation;
struct ModelObject;

// The original has all this in the layer itself, from +0x10 on.
class Scenery : public LayerGroups {
 public:
    enum class Turned : uint32_t { kNoGroup, kDone, kNotYet };

    // Everything of the file, off, with the models from the folders below `data`. A model that isn't there is left out; without one of those that stand in
    // many places no groups are made, as in the original. The lights come from the .bclgt beside the .bmssd. In 0x00195EA4
    Scenery(SceneLayer& layer, const SceneryFile& file, const std::string& data, const std::string& level, const std::string& scenario);
    ~Scenery() override;             // before its layer goes

    // A part of a large group in each call, so to be called until it is done. While one is being turned, any other name goes on with that one. @ 0x001D4D24
    Turned turn(const StringId& group, bool on);
    // The same, but for what is also in `staying`. Without such a group all of it. @ 0x001D4E18
    Turned turn(const StringId& group, bool on, const StringId& staying);
    // All of it now, after what still waits. 0x001D4D24 with its last argument 1
    void turn_at_once(const StringId& group, bool on);
    bool is_on(const StringId& group) const;         // all that is in it; false without such a group. @ 0x005E0718, 0x005E07C8, 0x005E058C
    // Adds what one of the two groups has and the other hasn't: `of_second`, what the second has. Places have no name and are left out. @ 0x001D9968
    void add_differing(const StringId& first, const StringId& second, bool of_second, std::vector<uint32_t>& names) const;
    void set_light_strength(uint32_t name, float strength);   // nothing without such a light. @ 0x001B7EC0
    // The light is as strong from now on as this color of the model's material is opaque, in every step; without a model it stays as it is. @ 0x005820CC, 0x00581F2C
    void have_light_follow(uint32_t name, const ModelObject* model, const StringId& material, uint32_t color);
    const float* color_of(const StringId& model, const StringId& material, uint32_t color) const;   // as it is now: four numbers. Null without such a model or material. @ 0x00582298
    void turn_thing(const StringId& name, bool on);           // nothing without such a one. @ 0x001E8F58
    void leave_out(const StringId& name, bool out, bool again);   // it isn't drawn, or is again, but goes on; `again`: a model's materials move from their first frame. Nothing without such a one. @ 0x00581F94
    void animate(const StringId& model, const LoadedAnimation& by);   // from its first frame, in all the places where it stands. Nothing without such a model. @ 0x00582050

 private:
    struct Named {
        uint32_t name;
        PassObject* thing;
    };
    struct Member {
        SceneryFile::Member file;
        PoolItem* place;             // null: found by its name
    };
    struct Group {
        uint32_t name;
        std::vector<Member> members;
    };
    struct Turning {                 // 12 bytes; the third number is always the same
        const Member* member;
        bool on;
    };

    ModelInPass* add(const StringId& name, const std::string& file, const std::string& textures);   // null when there is no such model
    void add_lights(const std::vector<SceneryFile::Light>& wanted, const StringId& path);   // with 0x001B749C
    void add(const StringId& name, PassObject& thing);
    void add_groups(const SceneryFile& file, const std::vector<PoolItem*>& places);
    const Group* find(const StringId& name) const;   // @ 0x001EEC70, the last of that name
    Turned turn(const Group* group, bool on, const Group* staying);
    template <class Each> static void each_not_in(const Group& group, const Group* other, Each&& each);
    bool turn_some();                // @ 0x001E8FEC, true: all that waited are turned
    void turn(const Turning& one);   // @ 0x001E8AE0

    SceneLayer& m_layer;
    std::vector<Named> m_names;      // +0x3C, the first of a name counts, 0x001E8F58
    std::vector<std::unique_ptr<HeldModel>> m_models;
    std::vector<std::unique_ptr<LightInPass>> m_lights;
    resource::Resource* m_light_file = nullptr;   // each light has its use of it in the original
    std::vector<PoolItem*> m_places; // +0xF0
    std::vector<Group> m_groups;     // +0xC0, the last added is found first
    std::vector<Turning> m_turning;  // +0x10
    size_t m_turned = 0;             // +0x28, how many of them are done
    bool m_ready = true;             // +0x2C, nothing is being turned
};

}  // namespace msr::game
