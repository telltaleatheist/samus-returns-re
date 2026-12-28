// The model of Samus and of the ball: one of several, by the suit. docs/entities.md, "Samus's model".
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/string.h"
#include "game/world/model_component.h"

namespace msr::resource { class Resource; }

namespace msr::game {

// vtable 0x006DC768
class CMultiModelUpdaterComponent : public CModelUpdaterComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x318;
    static CClass s_class;   // @ 0x00791340
    static void declare(Declare<CMultiModelUpdaterComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CMultiModelUpdaterComponent() = default;                         // @ 0x004031EC
    ~CMultiModelUpdaterComponent() override;                         // @ 0x00403260

    int32_t call(FunctionCall& given) override;                      // @ 0x004030A4
    virtual void choose_model() {}                                   // vtable +0x80. @ 0x00402834
    virtual void model_changed(const char* /*alias*/) {}             // vtable +0x84. @ 0x00402830

    // One more to choose from, loaded now; nothing when there is one of that alias. What its textures lack is looked for by the second file too.
    // @ 0x00402980
    void add_model(const char* alias, const char* file, const char* second);
    // The one of that alias in place of the one it has, which keeps its place, its joints' animation and its pass. False: it has it, or there is
    // none. @ 0x00402D68
    bool use_model(const char* alias);
    const char* alias() const { return m_alias.c_str(); }            // "sModelAlias". @ 0x005E7A80
    void set_alias(const char* alias) { use_model(alias); }          // @ 0x005E7A88
    void set_corner_lights(bool on);                                 // "SetVertexLightsEnabled". @ 0x0040292C

    bool m_corner_lights = false;                    // +0x314, whether the points that light corners fall on it

 private:
    struct Model {
        static constexpr uint32_t k3dsSize = 0x20;
        String alias;                                // +0x00
        StringId file;                               // +0x14
        // +0x18 not kept, 4 bytes: the second file, which nothing asks for again
        resource::Resource* resource;                // +0x1C, null when it can't be read. What is shown has the one of the alias at play
    };
    bool show(const Model& one);                                     // @ 0x00402E1C

    std::vector<Model> m_models;                     // +0x2E4, a table of names and one of models in the original
    String m_alias;                                  // +0x300, of the model it has
};

// vtable 0x006DC880
class CSamusModelUpdaterComponent : public CMultiModelUpdaterComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x320;
    static CClass s_class;   // @ 0x007913CC
    static void declare(Declare<CSamusModelUpdaterComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    void start() override;                                           // the suits' models. @ 0x00404068
    void player_is_reset(Blackboard&) override { choose_model(); }   // @ 0x00404E98
    int32_t call(FunctionCall& given) override;                      // @ 0x0040507C
    void choose_model() override;                                    // by the suit. @ 0x00404CAC
    void model_changed(const char* alias) override;                  // the ball's too. @ 0x00404894
    // Two of the colors that are mixed into each of her suit's materials, at once or over that time. @ 0x00404920
    void mix_suit_colors(const float (&one)[4], const float (&two)[4], float seconds = 0);
    void update_gun_color();                                         // "UpdateCurrentPrimaryWeaponColor". @ 0x00404EB4, not ported: it says so in the log

    StringId m_gun;                                  // +0x318, whose color the arm cannon has; none: the gun in use
    bool m_follows_suit = true;                      // +0x31C, until a file or a script selects a model
};

}  // namespace msr::game
