// Loads the tunables from a dump as the game does and prints every field, for shipped_values.py.
#include <cstdio>
#include <cstring>

#include "game/file/pack_manager.h"
#include "game/tunables/balance_file.h"
#include "game/tunables/tunable.h"
#include "platform/fs/storages.h"

using namespace msr;

namespace {
uint32_t bits(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
void print(const Value& value) {
    if (const auto* f = std::get_if<float>(&value)) std::printf("%08X", bits(*f));
    else if (const auto* i = std::get_if<int32_t>(&value)) std::printf("%08X", uint32_t(*i));
    else if (const auto* b = std::get_if<bool>(&value)) std::printf("%02X", *b);
    else if (const auto* s = std::get_if<const char*>(&value)) std::printf("\"%s\"", *s);
    else if (const auto* v = std::get_if<Vector3>(&value)) std::printf("%08X %08X %08X", bits(v->x), bits(v->y), bits(v->z));
}
}  // namespace

int main(int count, char** arguments) {
    if (count != 3) return 2;   // the dump, and an empty folder for saves
    std::string why;
    const auto rom = open_dump_files(arguments[1], &why);
    if (!rom) return std::printf("%s\n", why.c_str()), 2;
    const auto saves = open_save_files(arguments[2]);
    const auto files = file::start_files(rom.get(), saves.get());
    build_classes();
    if (!game::load_tunables(files->devices)) return std::printf("not loaded\n"), 1;
    for (const game::Tunable& t : game::tunables()) {
        std::printf("count\t%s\t%d\n", t.path.c_str(), t.object->loaded);
        for (const Field& f : *t.object->get_class()->fields) {
            std::printf("field\t%s\t%s\t", t.path.c_str(), f.name.c_str());
            print(f.get(*t.object));
            std::printf("\n");
        }
    }
    return 0;
}
