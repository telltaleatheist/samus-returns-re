#include "game/world/script_component.h"

#include <algorithm>
#include <cstring>

#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"

namespace msr::game {

constinit CClass CScriptComponent::s_class = a_class<CScriptComponent, CComponent>("CScriptComponent");

CScriptComponent::~CScriptComponent() {
    // Without a host the game is over, and its scripts with it.
    if (*m_path.c_str() && *m_name.c_str() && script::g_script_host) script::g_script_host->unload(m_name.c_str());
}

void CScriptComponent::set_params(MemoryStream& given) {
    CComponent::set_params(given);
    for (String* const each : {&m_path, &m_name}) {
        char text[MemoryStream::kText + 1] = "";
        if (given.has_more()) given.read_text(text);
        each->set(text);
    }
    if (*m_path.c_str() && *m_name.c_str()) script::g_script_host->load(m_path.c_str(), m_name.c_str(), true);
}

// FIX (A): a new path is kept whole, where the original writes it over the old one, however long that was.
int32_t CScriptComponent::call(FunctionCall& given) {
    static const StringId kPath("LuaFilePath");
    if (!(given.function == kPath)) return CComponent::call(given);
    if (!given.m30) {
        given.arguments.write(m_path.c_str(), uint32_t(std::strlen(m_path.c_str())) + 1);
        return 1;
    }
    char text[MemoryStream::kText + 1] = "";
    given.arguments.move_to(0);
    given.arguments.read_text(text);
    m_path.set(text);
    return 1;
}

void CScriptComponent::happened(int16_t kind, NamedValues& with) {
    static const StringId kFunction("CallbackName"), kFirst("Param1"), kSecond("Param2");
    String function, first, second;
    if ((kind != 1 && kind != 12 && kind != 13) || !with.get(kFunction.hash(), &function) || !*function.c_str()) return;
    if (kind >= 12) with.get(kFirst.hash(), &first);
    if (kind == 13) with.get(kSecond.hash(), &second);
    if (kind == 1) call_own(function.c_str());
    else if (kind == 12) call_own(function.c_str(), {first.c_str()});
    else call_own(function.c_str(), {first.c_str(), second.c_str()});
}

bool CScriptComponent::call_own(const char* function, Values values) {
    if (!function) return false;
    return call_function(std::string(m_name.c_str()) + "." + function, true, values);
}

// A space in the name doesn't count.
bool CScriptComponent::call_any(const char* name, Values values) {
    if (!name) return false;
    std::string known = name;
    std::erase(known, ' ');
    return call_function(known, false, values);
}

bool CScriptComponent::call_function(const std::string& name, bool with_entity, Values values) {
    const uint32_t id = name_hash(name.c_str());
    if (std::ranges::find(m_missing, id) != m_missing.end()) return false;
    lua_State* const L = lua::g_state;
    if (!script::find_function(L, name.c_str())) {
        m_missing.push_back(id);
        return false;
    }
    if (with_entity) script::push_object(L, *entity);
    const int count = script::push_values(L, values) + with_entity;
    return script::call_pushed(L, count, name.c_str()).worked;
}

}  // namespace msr::game
