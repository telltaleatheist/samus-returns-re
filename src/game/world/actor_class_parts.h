// The parts of an actor file that have settings or lists of their own. docs/actor-files.md.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "game/world/actor_class.h"

namespace msr::game {

// vtable 0x006DEA30
class CCharClassModelUpdaterComponent : public CCharClassComponent {
 public:
    static CClass s_class;   // @ 0x0078E94C
    static void declare(Declare<CCharClassModelUpdaterComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    Vector3 place_offset{0, 0, 0};     // +0x30
    Vector3 angle_offset{0, 0, 0};     // +0x3C
};

// vtable 0x006DCC0C
class CCharClassAnimationComponent : public CCharClassComponent {
 public:
    static CClass s_class;   // @ 0x0078D8BC
    static void declare(Declare<CCharClassAnimationComponent>& d);
    const CClass* get_class() const override { return &s_class; }
    ~CCharClassAnimationComponent() override;              // @ 0x0040F5E4
    void read_settings(data::FileReader& from) override;   // @ 0x0040F260
    void after_reading() override;                         // @ 0x0040F564

    List<StringId> brings;             // +0x30, animations of another actor, loaded as long as this one is
};

// vtable 0x006D5C68
class CCharClassFXComponent : public CCharClassComponent {
 public:
    struct Effect {
        static constexpr uint32_t k3dsSize = 0x0C;
        StringId name;                 // +0x00
        int32_t m04 = 0;               // +0x04
        int32_t kind = 0;              // +0x08; the original looks at its low byte only
    };
    static CClass s_class;   // @ 0x0078E8C0
    static void declare(Declare<CCharClassFXComponent>& d);
    const CClass* get_class() const override { return &s_class; }
    void read_settings(data::FileReader& from) override;   // @ 0x0039396C, but for the loading

    List<Effect> effects;              // +0x30
};

// vtable 0x006DCCD8
class CCharClassCollisionComponent : public CCharClassComponent {
 public:
    static CClass s_class;   // @ 0x007984E0
    static void declare(Declare<CCharClassCollisionComponent>& d);
    const CClass* get_class() const override { return &s_class; }
    void read_settings(data::FileReader& from) override;   // @ 0x00411008

    String shapes;                                         // +0x30
    bool m44 = false;                                      // +0x44
    bool m45 = false;                                      // +0x45
    Vector3 size_added_at_spawn_point{0, 0, 0};            // +0x48
};

// vtable 0x006E0200
class CCharClassMenuAnimationChangeComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x007911A4
    static void declare(Declare<CCharClassMenuAnimationChangeComponent>& d);
    const CClass* get_class() const override { return &s_class; }
};

// Ours: a part whose class isn't ported. It keeps what the file says after its calls as it is, the settings and what follows them.
class UnportedPart : public CCharClassComponent {
 public:
    explicit UnportedPart(const char* layout) : layout_(layout) {}
    void read_settings(data::FileReader& from) override;

    std::string text_setting(const char* name) const;   // the text of the setting of that name, as the file has it; empty for none

    std::vector<uint8_t> kept;   // ours alone: those bytes

 private:
    const char* layout_;         // ours alone: what follows the settings
};

// The letter of a setting's type, which a file names in words; 0 for a word it doesn't know. Inline at 0x0035DBAC.
char setting_letter(const char* type);

// An empty part for that component. Its class has the component's name, or that of the next class the component derives from, after
// "CCharClass". Inline at 0x001C471C.
std::unique_ptr<CCharClassComponent> make_part(const char* component);

}  // namespace msr::game
