// The script that a thing in a level brings along: a file whose functions the game calls for it. docs/lua.md, "The scripts of things"
#pragma once
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

#include "game/base/string.h"
#include "game/script/arguments.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr { class NamedValues; }

namespace msr::game {

// vtable 0x006CFA74
class CScriptComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x70;
    static CClass s_class;   // @ 0x0079AC60
    static void declare(Declare<CScriptComponent>&) {}
    const CClass* get_class() const override { return &s_class; }

    CScriptComponent() = default;                                    // @ 0x002F8034, 0x002F7BD0
    ~CScriptComponent() override;                                    // its script is in use once less. @ 0x002F80B4

    void set_params(MemoryStream& given) override;                   // a file and a name, and it is loaded. @ 0x002F7F34
    void pre_begin_play() override { call_own("PreBeginPlay"); }     // @ 0x002F7C6C
    void begin_play() override { call_own("BeginPlay"); }            // @ 0x002F7E14
    int32_t call(FunctionCall& given) override;                      // @ 0x002F7E30
    void happened(int16_t kind, NamedValues& with);                  // an action calls one of its functions. vtable +0x74. @ 0x002F7C90

    // Both answer whether the function was there and ended without an error. One that isn't there is not looked for again.
    using Values = std::initializer_list<script::ScriptValue>;
    bool call_own(const char* function, Values values = {});         // of its script, given its entity first. @ 0x0020F0F0
    bool call_any(const char* name, Values values = {});             // of any script, "Name.Function". @ 0x00203D84

    std::vector<uint32_t> m_missing;                 // +0x30, the functions that weren't there, by the hashes of their names
    String m_path;                                   // +0x48, the script's file
    String m_name;                                   // +0x5C, and the table with its functions

 private:
    bool call_function(const std::string& name, bool with_entity, Values values);
};

// An entity's, or null.
inline CScriptComponent* script_of(const CEntity& entity) { return dynamic_cast<CScriptComponent*>(entity.way(Way::kScript)); }

}  // namespace msr::game
