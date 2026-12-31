// Our side of the Lua tests: the game's Lua as the program has it, in the game's float mode.
//   lua_probe run FILE      what the script prints, and how it ends
//   lua_probe dump FILE     its bytecode
//   lua_probe all           stdin: scripts, each its name and its text, both with a 4-byte size before them. Answers for each with
//                           its bytecode and then with what it prints and how it ends, both the same way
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

std::string said;

lua_State* start() {
    msr::lua::hooks.print = [](const char* text) { said += text; };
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

// What the script gives: its bytecode, or what it prints and how it ends.
std::string script(bool dump, const std::string& text, const std::string& name) {
    said.clear();
    lua_State* L = start();
    int status = luaL_loadbuffer(L, text.data(), text.size(), name.c_str());
    if (status == 0 && dump) {
        std::string code;
        lua_dump(L, append, &code);
        lua_close(L);
        return code;
    }
    if (status == 0)
        status = lua_pcall(L, 0, 0, 0);
    if (status != 0) {
        const char* error = lua_tostring(L, -1);
        said += "status " + std::to_string(status) + ": " + (error ? error : "(null)") + "\n";
    }
    lua_close(L);
    return said;
}

int file(bool dump, const char* path) {
    const char* slash = std::strrchr(path, '/');
    const std::string out = script(dump, read_all(path), std::string("@") + (slash ? slash + 1 : path));
    std::fwrite(out.data(), 1, out.size(), stdout);
    return 0;
}

bool read_sized(std::string& text) {
    uint32_t size;
    if (std::fread(&size, 4, 1, stdin) != 1)
        return false;
    text.resize(size);
    return std::fread(text.data(), 1, size, stdin) == size;
}

void write_sized(const std::string& text) {
    const uint32_t size = static_cast<uint32_t>(text.size());
    std::fwrite(&size, 4, 1, stdout);
    std::fwrite(text.data(), 1, size, stdout);
}

int all() {
    for (std::string name, text; read_sized(name);) {
        if (!read_sized(text))
            return 1;
        for (bool dump : {true, false})
            write_sized(script(dump, text, "@" + name));
        std::fflush(stdout);
    }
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
        return file(mode == "dump", arguments[2]);
    if (mode == "all" && count == 2)
        return all();
    if (mode == "again" && count == 2)
        return again();
    if (mode == "random" && count >= 3)
        return random_numbers(std::atoi(arguments[2]), arguments + 3);
    std::fprintf(stderr, "lua_probe run FILE | dump FILE | all | again | random COUNT SEED...\n");
    return 2;
}
