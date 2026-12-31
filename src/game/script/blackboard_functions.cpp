#include "game/script/blackboard_functions.h"

#include <string_view>

#include "game/script/arguments.h"
#include "game/script/script_host.h"

namespace msr::script {
namespace blackboards {

// @ 0x00230A80, 0x0023F14C, 0x0023F8AC
int exists_props(lua_State* L, game::Blackboard& board) {
    const char* section = nullptr;
    return push_values(L, {read_arguments(L, "s", &section) && board.has_section(name_hash(section))});
}

// Makes the section when it isn't there. @ 0x0022EC4C, 0x0023DE3C, 0x0023F1E0
int exists_prop(lua_State* L, game::Blackboard& board) {
    const char* section = nullptr;
    const char* name = nullptr;
    return push_values(L, {read_arguments(L, "ss", &section, &name) && board.has_value(name_hash(section), StringId(name))});
}

// Gives nothing back, not nil, when there is no such value. Makes the section when it isn't there. @ 0x0022A8AC, 0x002381AC, 0x0023B168
int get_prop(lua_State* L, game::Blackboard& board) {
    const char* section_name = nullptr;
    const char* value_name = nullptr;
    if (!read_arguments(L, "ss", &section_name, &value_name))
        return 0;
    const uint32_t section = name_hash(section_name);
    const StringId name(value_name);
    const auto give = [&]<class V>(V value) {
        board.get(section, name, &value);
        if constexpr (std::is_same_v<V, String>)
            return push_values(L, {value.c_str()});
        else
            return push_values(L, {value});
    };
    switch (board.kind_of(section, name)) {
        case 'b': return give(false);
        case 'f': return give(0.0f);
        case 'i': return give(int32_t{0});
        case 's': return give(String(""));
        default: return 0;
    }
}

// Section, name, a letter for the kind, value. Does nothing when a value of another kind is there. @ 0x0022ACE4, 0x002385E4, 0x0023B674
int set_prop(lua_State* L, game::Blackboard& board) {
    const char* const section_name = luaL_checkstring(L, 1);
    const char* const value_name = luaL_checkstring(L, 2);
    const std::string_view kind = luaL_checkstring(L, 3);
    const uint32_t section = name_hash(section_name);
    const StringId name(value_name);
    if (kind.size() != 1)
        return 0;
    const char there = board.kind_of(section, name);
    if (there != 'n' && there != kind[0])
        return 0;
    switch (kind[0]) {
        case 'b': board.set(section, name, check_boolean(L, 4)); break;
        case 'f': board.set(section, name, static_cast<float>(luaL_checknumber(L, 4))); break;
        case 'i': board.set(section, name, static_cast<int32_t>(luaL_checkinteger(L, 4))); break;
        case 's': board.set(section, name, String(luaL_checkstring(L, 4))); break;
        default: break;
    }
    return 0;
}

// Gives back 1 without a value pushed when it was read: the script gets the last argument, or this function without one. @ 0x00225E60, 0x002335C4
int load(lua_State*, game::Blackboard& board) {
    return board.load([](const std::string& path, std::string* data) { return g_script_host->read(path, data); });
}

// @ 0x0022786C, 0x00234B58, 0x00236B38
int reset(lua_State*, game::Blackboard& board) {
    board.clear();
    return 0;
}

// FIX (A): what is no text in the list, the original measures at null. @ 0x0024260C, 0x00245218
int reset_with_exception_list(lua_State* L, game::Blackboard& board) {
    std::vector<std::string> sections;
    if (read_arguments(L, "S", &sections)) {
        std::vector<uint32_t> ids;
        for (const std::string& section : sections)
            ids.push_back(name_hash(section));
        board.remove_all_but(ids);
    }
    return 0;
}

}  // namespace blackboards

int copy_board_to_checkpoint_and_save(lua_State*) {
    game::GameObject& game = *game::g_game;
    game.m_checkpoint_board.copy_from(&game.m_board);
    game.m_saved_board.copy_from(&game.m_checkpoint_board);
    return 0;
}

// FIX (A): for another word than the three, the original looks for the section in a blackboard at null.
int delete_blackboard_section(lua_State* L) {
    const char* which = nullptr;
    const char* section = nullptr;
    if (!read_arguments(L, "ss", &which, &section))
        return 0;
    const std::string_view word = which;
    game::GameObject& game = *game::g_game;
    game::Blackboard* const board = word == "savedata"     ? &game.m_saved_board
                                    : word == "checkpoint" ? &game.m_checkpoint_board
                                    : word == "current"    ? &game.m_board
                                                           : nullptr;
    if (board)
        board->remove(name_hash(section));
    return 0;
}

}  // namespace msr::script
