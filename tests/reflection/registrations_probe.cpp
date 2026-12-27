// Says what our program registers, for registrations.py. Then reads lines of class, field and text, separated by tabs, and
// says which number each stores in a field that holds an enum.
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>

#include "game/reflection/class.h"
#include "game/tunables/tunable.h"

using namespace msr;
using namespace msr::game;

namespace {
std::string shown(const Value& value) {
    char text[64];
    const auto bits = [](float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; };
    switch (letter_of(value)) {
        case 'f': std::snprintf(text, sizeof text, "%08" PRIX32, bits(std::get<float>(value))); return text;
        case 'i': std::snprintf(text, sizeof text, "%08" PRIX32, uint32_t(std::get<int32_t>(value))); return text;
        case 'b': return std::get<bool>(value) ? "01" : "00";
        case 'v': {
            const Vector3 v = std::get<Vector3>(value);
            std::snprintf(text, sizeof text, "%08" PRIX32 " %08" PRIX32 " %08" PRIX32, bits(v.x), bits(v.y), bits(v.z));
            return text;
        }
        default: {
            const char* const its = std::get<const char*>(value);   // null: a text that is only read has no default
            return std::string("\"") + (its ? its : "") + "\"";
        }
    }
}

struct Room {
    std::unique_ptr<char[]> bytes;
    CTypedObject* object;
    Room(const CClass& c, char fill) : bytes(new char[c.code->size + 16]) {
        std::memset(bytes.get(), fill, c.code->size + 16);
        object = c.code->construct(bytes.get());
    }
};

// What the constructor alone leaves in a field: the same whatever the memory held before, or it doesn't write it.
std::string constructed(const Field& f, const Room& a, const Room& b) {
    if (!f.offset) return "-";
    const ptrdiff_t at = f.offset();
    const char letter = letter_of(f.initial);
    const size_t size = letter == 'v' ? 12 : letter == 'b' ? 1 : letter == 's' ? 0 : 4;
    const auto* in_a = reinterpret_cast<const char*>(a.object) + at;
    const auto* in_b = reinterpret_cast<const char*>(b.object) + at;
    if (std::memcmp(in_a, in_b, size) != 0) return "unset";
    const std::string first = shown(f.get(*a.object));
    return first == shown(f.get(*b.object)) ? first : "unset";
}
}  // namespace

int main() {
    build_classes();
    for (const CClass* c : all_classes()) {
        const char* makes = !c->code->create ? "abstract" : c->derives_from(&CTunable::s_class) ? "null" : "object";
        std::printf("class\t%s\t%s\t%s\n", c->name, c->parent ? c->parent->name : "", makes);
        std::unique_ptr<Room> a, b;
        if (c->code->construct) a = std::make_unique<Room>(*c, '\0'), b = std::make_unique<Room>(*c, '\xA5');
        for (const Field& f : *c->fields)
            std::printf("field\t%s\t%s\t%d\t%c\t%s\t%td\t%s\n", c->name, f.name.c_str(), f.kind,
                        letter_of(f.initial), shown(f.initial).c_str(), f.offset ? f.offset() : -1,
                        a ? constructed(f, *a, *b).c_str() : "-");
        for (const Function& f : *c->functions) std::printf("function\t%s\t%s\t%s\n", c->name, f.name.c_str(), f.letters);
        if (b) {
            for (const Field& f : *c->fields) {   // something else in every field first
                if (!f.offset) continue;
                const char letter = letter_of(f.initial);
                if (letter == 's' && f.set) f.set(*b->object, "before");
                // A text now says so. An enum doesn't, and gets a number that is none of its own; a text's pointer must stay whole.
                if (letter != 's' || shown(f.get(*b->object)) != "\"before\"")
                    std::memset(reinterpret_cast<char*>(b->object) + f.offset(), 0x55,
                                 letter == 'v' ? 12 : letter == 'b' || letter == 's' ? 1 : 4);
            }
            b->object->set_defaults();
            for (const Field& f : *c->fields)
                std::printf("after\t%s\t%s\t%s\n", c->name, f.name.c_str(), shown(f.get(*b->object)).c_str());
        }
        if (c->code->create)
            if (CTypedObject* const made = c->code->create()) {
                for (const Field& f : *c->fields) {   // what goes through a function of the class is in "after" alone
                    if (!f.set || !f.offset) continue;
                    const std::string its = shown(f.get(*made));
                    if (!b) f.set(*made, f.initial);   // an enum's default may be none of its names, and reads as something else
                    if (its != shown(f.get(b ? *b->object : *made)))   // a class may have defaults of its own
                        std::printf("wrong\t%s\t%s\tisn't its default in a new object\n", c->name, f.name.c_str());
                }
                delete made;
            }
    }
    for (const Tunable& t : tunables()) std::printf("tunable\t%s\t%s\n", t.object->get_class()->name, t.path.c_str());
    std::printf("end\n");
    std::fflush(stdout);
    for (std::string line; std::getline(std::cin, line);) {
        const size_t one = line.find('\t'), two = line.find('\t', one + 1);
        const std::string text = line.substr(two + 1);
        std::string answer = "-";   // no class that has the field can be made yet
        for (const CClass* c : all_classes())
            if (line.substr(0, one) == c->name) {
                const Field* f = c->field(StringId(line.substr(one + 1, two - one - 1).c_str()));
                // An abstract class's fields are tried in the first class that has them and can be made.
                for (const CClass* made : all_classes())
                    if (made->derives_from(c) && made->code->construct) {
                        Room room(*made, '\0');
                        reinterpret_cast<unsigned char*>(room.object)[f->offset()] = 0x55;   // so what it leaves alone shows
                        f->set(*room.object, text == "(null)" ? nullptr : text.c_str());
                        char number[8];
                        std::snprintf(number, sizeof number, "%02X",
                                      reinterpret_cast<const unsigned char*>(room.object)[f->offset()]);
                        answer = number;
                        break;
                    }
            }
        std::printf("%s\n", answer.c_str());
        std::fflush(stdout);
    }
}
