// An entity's colliders: read from its own file, in the level's space while it is in play, and taken along with it. docs/collision.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/collision/collider.h"
#include "game/world/component.h"

namespace msr { class NamedValues; }
namespace msr::file { class Registry; }

namespace msr::game {

class TouchListener;

// vtable 0x006D3360
class CCollisionComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x94;
    static CClass s_class;   // @ 0x00790778
    static void declare(Declare<CCollisionComponent>&);
    const CClass* get_class() const override { return &s_class; }

    CCollisionComponent() = default;                                 // @ 0x00361D58
    ~CCollisionComponent() override;                                 // @ 0x00361E80

    void start() override;                                           // reads its file. @ 0x0035E1A0
    void renew() override;                                           // its colliders on the layers of its file. @ 0x0035FFD0
    void put_away() override { turned_off(); }                       // @ 0x0035F2C8
    void begin_play() override;                                      // @ 0x00361D10
    void step(float delta) override;                                 // @ 0x0014B344
    void turned_on() override;                                       // into the level's space. @ 0x00361D34
    void turned_off() override;                                      // and out of it. @ 0x0035EF6C
    void placed(const Vector3&) override { place_all(true); }

    // One more, as an actor file's call "CreateCollider" says: five texts (name, kind, bone, layers, shape), the shape's numbers. With
    // anything after them it is kept in the space's tree (Collider::m_in_tree). @ 0x0035EA28, 0x0035E4B4
    void create_collider(MemoryStream& given);
    // One more, of that kind and shape, which goes along with the entity or not: then where it is its shape says. @ 0x0035E4B4
    Collider& add(const StringId& name, const StringId& kind, uint16_t layers, const char* shape, bool goes_along = false);
    void remove(const StringId& name);               // the first of that name. @ 0x0035F6B4
    // The first collider of that name, put where the entity is now, or null. @ 0x0019DEA4
    Collider* find(const StringId& name);
    Collider* find_kind(const StringId& kind);                       // the same for the first of that kind. @ 0x005B4F3C
    const StringId& kind_of(const Collider& which) const;            // empty for one that isn't its own. @ 0x005B4BCC
    // The same for the first with its mark (Collider::m8A) that is on one of the layers. @ 0x005B51F8
    Collider* find_marked(uint32_t layers);
    std::vector<Collider*> all_marked(uint32_t layers);              // the same for all of those. @ 0x005B5268
    // Whether a shape there touches one with its mark that is on one of the layers; told of each until it has enough. @ 0x005B4C1C
    bool test_shape(uint32_t layers, Shape& shape, const Matrix& place, TouchListener* listener);
    // The first of that name is on these layers too: which that is, or null. Or all of that name are on them no more. @ 0x00360B38, 0x003618A0
    Collider* add_layers(const StringId& name, uint32_t layers);
    void take_layers(const StringId& name, uint32_t layers);
    // The same for all of a kind: each put where the entity is now; on these layers too; or on them no more. @ 0x005B4FE0, 0x0035F368, 0x00361444
    std::vector<Collider*> all_of_kind(const StringId& kind);
    void add_layers_of_kind(const StringId& kind, uint32_t layers);
    void take_layers_of_kind(const StringId& kind, uint32_t layers);
    // Puts one of its colliders where the entity is. Without `always` only while it is in the space, and once a step. @ 0x00203FCC
    void place(const Collider& which, bool always);
    // All that are on any layer. Without `always` only when its file has them follow. @ 0x0014B368
    void place_all(bool always);
    void follow(bool on);                                            // or not; when they do again they are put there at once. @ 0x00361CF4

    std::vector<ColliderRow> m_rows;                 // +0x30
    bool m_in_space = false;                         // +0x48
    bool m_follows = true;                           // +0x49, its settings' +0x44: each step, not only when it is put somewhere
    bool m_was_in_space = false;                     // +0x4A, before an action took them out, or since something would have put them in
    bool m_action_takes_out = false;                 // +0x4B
    const void* m_action_says = nullptr;             // +0x4C, the tag "Modify Collider State", or while it is frozen "Freeze In Frame", that they are changed by now, or null
    // +0x50 not kept, 68 bytes: not known, and a handle to its frozen part, which 0x0035EE08 looks up

    // Each collider's layers are those of its file again, and her movement chooses which can be hit.
    void as_in_file();                                               // @ 0x0035FFF0

    static const file::Registry* s_files;            // ours alone: where their files are read from; set by ActorClasses

    // As its action at play says: on other layers while it has "Modify Collider State" (or, frozen, "Freeze In Frame"), out of the space while it has "Disable Colliders".
    // @ 0x0035F810
    void follow_action();

 private:
    void place(ColliderRow& row, bool always);                       // @ 0x001EBF04
    void put_in_space();                                             // @ 0x0035ECA0
    void change_as(NamedValues& arguments, bool from_file);          // of that tag: from the layers they have, or from its file's. @ 0x00360F7C, 0x00360244
    void drop_other_side();                                          // @ 0x0035F99C
};

void move_to(Collider& which, const Matrix& to);     // @ 0x00192CDC

}  // namespace msr::game
