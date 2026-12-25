#include "game/world/scenery_file.h"

namespace msr::game {

namespace {

constexpr size_t kHead = 8;   // what the file is, and its version: nothing looks at them

// As many as the file says, one after another.
template <class Read>
void each(data::FileReader& from, Read read) {
    for (int32_t left = from.take<int32_t>(); left > 0 && from.good(); --left) read();
}

}  // namespace

bool read_scenery_file(data::FileReader& from, SceneryFile& out) {
    from.skip(kHead);
    each(from, [&] {
        const StringId name(from.text());
        out.models.push_back({name, from.flag()});
        from.skip(2 + sizeof(int32_t) + 7 * sizeof(float));
    });
    each(from, [&] {
        SceneryFile::Repeated& one = out.repeated.emplace_back();
        one.name = StringId(from.text());
        each(from, [&] { one.places.push_back(from.take<SceneryFile::Place>()); });
    });
    each(from, [&] { from.text(); });   // names that nothing is made of
    each(from, [&] {
        SceneryFile::Light& light = out.lights.emplace_back();
        light.name = StringId(from.text());
        for (uint8_t& flag : light.flags) flag = from.take<uint8_t>();
        light.number = from.take<int32_t>();
        for (float& strength : light.strengths) strength = from.take<float>();
        light.pulse = from.take<int32_t>();
        for (float& number : light.pulse_numbers) number = from.take<float>();
    });
    each(from, [&] { from.text(); });   // the same
    each(from, [&] {
        SceneryFile::Group& group = out.groups.emplace_back();
        group.name = StringId(from.text());
        from.skip(sizeof(int32_t));     // room for its members
        each(from, [&] {
            const auto kind = from.take<uint32_t>();
            each(from, [&] { group.members.push_back({kind, from.take<uint32_t>()}); });
        });
    });
    return from.good();
}

}  // namespace msr::game
