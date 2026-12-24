// Our side of the Lua tests: the game's Lua as the program has it, in the game's float mode.
//   lua_probe run FILE      what the script prints, and how it ends
//   lua_probe dump FILE     its bytecode
//   lua_probe again         stdin: chunks, each a 4-byte size and its bytes. Loads each and answers the same way with its
//                           bytecode, or with a size of 0 and the error on stderr
//   lua_probe random COUNT SEED...   COUNT numbers after each seed; the first ones before any seed
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/lua/lua_state.h"

namespace {

int append(lua_State*, const void* data, size_t size, void* out) {
    static_cast<std::string*>(out)->append(static_cast<const char*>(data), size);
    return 0;
}

lua_State* start() {
    msr::lua::hooks.print = [](const char* text) { std::fputs(text, stdout); };
    lua_State* L = msr::lua::new_state();
    msr::lua::open_libraries(L);
    return L;
}

std::string read_all(const char* path) {
    std::string text;
    if (std::FILE* file = std::fopen(path, "rb")) {
        char part[65536];
        for (size_t n; (n = std::fread(part, 1, sizeof part, file)) > 0;)
            text.append(part, n);
        std::fclose(file);
    }
    return text;
}

int script(bool dump, const char* path) {
    const std::string text = read_all(path);
    const char* slash = std::strrchr(path, '/');
    const std::string name = std::string("@") + (slash ? slash + 1 : path);
    lua_State* L = start();
    int status = luaL_loadbuffer(L, text.data(), text.size(), name.c_str());
    if (status == 0 && dump) {
        std::string code;
        lua_dump(L, append, &code);
        std::fwrite(code.data(), 1, code.size(), stdout);
        lua_close(L);
        return 0;
    }
    if (status == 0)
        status = lua_pcall(L, 0, 0, 0);
    if (status != 0)
        std::printf("status %d: %s\n", status, lua_tostring(L, -1) ? lua_tostring(L, -1) : "(null)");
    lua_close(L);
    return 0;
}

int again() {
    lua_State* L = start();
    for (uint32_t size; std::fread(&size, 4, 1, stdin) == 1;) {
        std::string chunk(size, '\0'), code;
        if (std::fread(chunk.data(), 1, size, stdin) != size)
            return 1;
        if (luaL_loadbuffer(L, chunk.data(), size, "=chunk") == 0)
            lua_dump(L, append, &code);
        else
            std::fprintf(stderr, "%s\n", lua_tostring(L, -1));
        lua_settop(L, 0);
        const uint32_t answer = static_cast<uint32_t>(code.size());
        std::fwrite(&answer, 4, 1, stdout);
        std::fwrite(code.data(), 1, code.size(), stdout);
    }
    lua_close(L);
    return 0;
}

int random_numbers(int count, char** seeds) {
    for (;; ++seeds) {
        for (int i = 0; i < count; ++i)
            std::printf("%d\n", msr::crt::random());
        if (*seeds == nullptr)
            return 0;
        msr::crt::seed_random(static_cast<uint32_t>(std::strtoull(*seeds, nullptr, 0)));
    }
}

}  // namespace

int main(int count, char** arguments) {
    const std::string mode = count > 1 ? arguments[1] : "";
    msr::crt::set_game_float_mode();
    if ((mode == "run" || mode == "dump") && count == 3)
        return script(mode == "dump", arguments[2]);
    if (mode == "again" && count == 2)
        return again();
    if (mode == "random" && count >= 3)
        return random_numbers(std::atoi(arguments[2]), arguments + 3);
    std::fprintf(stderr, "lua_probe run FILE | dump FILE | again | random COUNT SEED...\n");
    return 2;
}
