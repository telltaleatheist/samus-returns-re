// Our actor files on the requests of tests/world/actor_files.py, which has the original's side. stdin: a command to a line; stdout:
// what each answers, then what is read, all of it.
#include <bit>
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "game/file/pack_manager.h"
#include "game/world/actor_class_parts.h"
#include "game/world/actor_classes.h"

#include "printing_cartridge.h"

using namespace msr;
using namespace msr::game;

namespace {

unsigned bits(float value) { return std::bit_cast<uint32_t>(value); }

void show_bytes(const uint8_t* bytes, size_t count) {
    for (size_t i = 0; i < count; ++i) std::printf("%02x", bytes[i]);
}

void show_stream(const MemoryStream& stream) {
    MemoryStream copy;
    copy.write(stream);
    copy.move_to(0);
    std::vector<uint8_t> bytes(copy.size());
    copy.read(bytes.data(), copy.size());
    show_bytes(bytes.data(), bytes.size());
}

void show_part(const CCharClassComponent& part) {
    std::printf("part %s %s %08x %d %s", part.name.c_str(), part.component.c_str(), bits(part.interval), part.m14,
                dynamic_cast<const UnportedPart*>(&part) ? "" : part.get_class()->name);
    if (const auto* const p = dynamic_cast<const UnportedPart*>(&part)) show_bytes(p->kept.data(), p->kept.size());
    if (const auto* const p = dynamic_cast<const CCharClassModelUpdaterComponent*>(&part))
        for (const Vector3& v : {p->place_offset, p->angle_offset}) std::printf(" %08x %08x %08x", bits(v.x), bits(v.y), bits(v.z));
    if (const auto* const p = dynamic_cast<const CCharClassAnimationComponent*>(&part))
        for (const StringId& tree : p->trees) std::printf(" %s", tree.c_str());
    if (const auto* const p = dynamic_cast<const CCharClassFXComponent*>(&part))
        for (const auto& effect : p->effects) std::printf(" %s,%d,%d", effect.name.c_str(), effect.m04, effect.kind);
    if (const auto* const p = dynamic_cast<const CCharClassCollisionComponent*>(&part)) {
        const Vector3& v = p->size_added_at_spawn_point;
        std::printf(" %s %d %d %08x %08x %08x", p->shapes.c_str(), p->m44, p->m45, bits(v.x), bits(v.y), bits(v.z));
    }
    std::printf("\n");
    for (const PartCall& call : part.calls) {
        std::printf("call %s %d %d", call.name.c_str(), call.m08, call.skipped);
        for (const NamedValues::Entry& entry : call.arguments->entries()) std::printf(" %08x%c%u", entry.id, entry.kind, entry.place);
        std::printf(" ");
        show_stream(call.arguments->values());
        std::printf(" %s %s %u %d %d ", call.call.part.c_str(), call.call.function.c_str(), call.start, call.call.from == &call, call.call.m30);
        show_stream(call.call.arguments);
        std::printf("\n");
    }
}

void show(const std::string& name, const CCharClass& one) {
    std::printf("actor %s %s %s %d", name.c_str(), one.name.c_str(), one.model.c_str(), one.users);
    std::printf(" %d %08x %08x %08x %08x %08x %08x %08x %08x %08x", one.mE4, bits(one.mE8), bits(one.mEC), bits(one.mF0), bits(one.scale), bits(one.mF8),
                bits(one.mFC.x), bits(one.mFC.y), bits(one.mFC.z), bits(one.m108));
    std::printf(" %d %d %d %d %d %d %d needs", one.m10C, one.m110, one.m114, one.m115, one.m116, one.not_enemy, one.m11C);
    for (const StringId& needed : one.needs) std::printf(" %s", needed.c_str());
    std::printf(" and");
    for (const StringId& needed : one.m9C) std::printf(" %s", needed.c_str());
    std::printf("\n");
    for (const auto& part : one.parts) show_part(*part);
}

}  // namespace

int main() {
    build_classes();
    Cartridge rom("rom:/"), save("data:/");
    std::unique_ptr<file::Files> files;
    std::unique_ptr<ActorClasses> actors;
    std::vector<std::string> names;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name, more;
        words >> what >> name >> more;
        const auto bytes = [&more] {
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < more.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(more.substr(i, 2), nullptr, 16)));
            return data;
        };
        if (what == "new") {
            actors.reset();
            files.reset();
            rom.files.clear();
            names.clear();
        } else if (what == "file") {
            rom.files[name] = {"whole", bytes()};
        } else if (what == "name") {
            names.push_back(name);
        } else if (what == "boot") {
            files = file::start_files(&rom, &save);
            actors = std::make_unique<ActorClasses>(files->devices);
            std::printf("table %d\n", files->table_read);
        } else if (what == "use") {
            const CCharClass* const used = actors->use(StringId(name.c_str()), more.c_str());
            std::printf("used %d\n", used != nullptr);
            for (const std::string& known : names.empty() ? std::vector{name} : names)
                if (const CCharClass* const one = actors->find(StringId(known.c_str())))
                    show(known, *one);
        } else if (what == "damaged") {
            const std::vector<uint8_t> data = bytes();
            const std::unique_ptr<uint8_t[]> exact(new uint8_t[data.size()]);   // a sanitizer sees a read past it
            std::copy(data.begin(), data.end(), exact.get());
            std::printf("read %d\n", CCharClass().read({exact.get(), data.size()}));
        }
    }
    return 0;
}
