#include "game/world/level_sounds.h"

#include <memory>
#include <utility>

#include "crt/arm_float.h"
#include "game/collision/shape.h"
#include "game/data/file_reader.h"
#include "game/world/area_components.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/placed_sound.h"
#include "game/world/scenario.h"

namespace msr::game {
namespace {

using crt::canonical;

template <class Pass> void counted(data::FileReader& from, Pass pass) {
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) pass();
}

Vector3 vector(data::FileReader& from) {
    const auto x = from.take<float>(), y = from.take<float>();
    return {x, y, from.take<float>()};
}

// Boxes by half their size, circles, polygons with their corners. Only the first box counts, else the first circle, else the first polygon. The first two
// are where the area is; a polygon's corners are around it. Null without any. @ 0x001ABF58
std::unique_ptr<Shape> read_area_shape(data::FileReader& from, const Vector3& at) {
    std::unique_ptr<Shape> shape;
    counted(from, [&] {
        const auto x = from.take<float>(), y = from.take<float>();
        if (shape) return;
        auto box = std::make_unique<BoxShape>();                     // @ 0x001E52D0
        box->m_least = {canonical(at.x - x), canonical(at.y - y)};
        box->m_most = {canonical(at.x + x), canonical(at.y + y)};
        shape = std::move(box);
    });
    counted(from, [&] {
        const auto radius = from.take<float>();
        if (shape) return;
        auto circle = std::make_unique<CircleShape>();               // @ 0x001D1A80
        circle->m_middle = {at.x, at.y};
        circle->m_radius = radius;
        shape = std::move(circle);
    });
    counted(from, [&] {
        Polygon polygon;
        polygon.m_closed = true;
        counted(from, [&] {
            const auto x = from.take<float>(), y = from.take<float>();
            polygon.m_corners.append({{x, y}, 0});
        });
        if (shape) return;
        auto polygons = std::make_unique<PolygonsShape>();
        polygons->m_polygons.append(polygon);
        polygons->m_solid = true;
        polygons->m_place.rows[0][3] = at.x, polygons->m_place.rows[1][3] = at.y, polygons->m_place.rows[2][3] = at.z;
        shape = std::move(polygons);
    });
    return shape;
}

// In 0x00189EEC, 0x00189A4C and 0x00189654
CEntity* make_sounding(EntityLists& lists, Scenario& to, const char* name) {
    auto* const entity = new CEntity;                                // @ 0x001A4C24
    entity->name = StringId(lists.free_name(name).c_str());
    entity->waits_for_group = true;
    to.m_actors.emplace_back(entity);                                // 0x001BB3A8
    entity->listed_by = &to;
    return entity;
}

CComponent* add_part(CEntity& to, const char* name, const char* component, float interval) {
    std::unique_ptr<CComponent> part = make_component(StringId(component));
    if (!part) return nullptr;
    auto* const settings = new CCharClassComponent;
    settings->name = StringId(name);
    settings->component = StringId(component);
    settings->interval = interval;
    settings->m14 = 1;
    part->take_settings(settings, true);
    CComponent* const its = part.get();
    to.add(std::move(part));
    return its;
}

void stand(CEntity& entity, const Vector3& at) {
    entity.place.m_matrix.rows[0][3] = at.x, entity.place.m_matrix.rows[1][3] = at.y, entity.place.m_matrix.rows[2][3] = at.z;
    entity.was_placed = true;
}

// @ 0x00189EEC
void read_placed_sound(data::FileReader& from, EntityLists& lists, Scenario& to) {
    const char* const name = from.text();
    const Vector3 at = vector(from);
    const bool repeats = from.flag();
    const auto every = from.take<float>(), near = from.take<float>(), far = from.take<float>();
    const char* sounds[CPositionalSoundComponent::kSounds];
    for (const char*& each : sounds) each = from.text();
    const auto volume = from.take<float>(), pitch = from.take<float>();
    const bool is_on = from.flag();
    const auto across = from.take<float>(), up = from.take<float>();
    if (!from.good()) return;
    CEntity& entity = *make_sounding(lists, to, name);
    auto* const part = dynamic_cast<CPositionalSoundComponent*>(add_part(entity, "POSITIONALSOUND", "CPositionalSoundComponent", 0.05f));
    add_part(entity, "SCRIPT", "CScriptComponent", -1.0f);
    entity.sort_parts();
    entity.start_parts();
    stand(entity, at);
    if (part) {
        part->m_volume = volume, part->m_pitch = pitch, part->m_near = near, part->m_far = far;
        part->m_repeats = repeats, part->m_every = every;
        part->m_sound1.set(sounds[0]), part->m_sound2.set(sounds[1]), part->m_sound3.set(sounds[2]), part->m_sound4.set(sounds[3]);
        part->m_across = across, part->m_up = up;
    }
    entity.turn(is_on);
}

// @ 0x00189A4C
void read_sound_area(data::FileReader& from, EntityLists& lists, Scenario& to) {
    constexpr uint16_t kLayers = 0x4000;
    const char* const name = from.text();
    const Vector3 at = vector(from);
    const auto fade_in = from.take<float>(), fade_out = from.take<float>(), volume = from.take<float>(), pitch = from.take<float>();
    const char* const loop = from.text();
    const char* const enter = from.text();
    const char* const exit = from.text();
    std::unique_ptr<Shape> shape = read_area_shape(from, at);
    if (!from.good()) return;
    CEntity& entity = *make_sounding(lists, to, name);
    auto* const area = dynamic_cast<CAreaSoundComponent*>(add_part(entity, "TRIGGER", "CAreaSoundComponent", 0.1f));
    entity.sort_parts();
    stand(entity, at);
    if (area) {
        area->m_volume = volume, area->m_pitch = pitch, area->m_fade_in = fade_in, area->m_fade_out = fade_out;
        area->use_shape(std::move(shape), kLayers);
        area->m_loop_sound = StringId(loop), area->m_enter_sound = StringId(enter), area->m_exit_sound = StringId(exit);
    }
    entity.start_parts();
    entity.turn(true);
}

// @ 0x00189654
void read_music_area(data::FileReader& from, EntityLists& lists, Scenario& to) {
    const char* const name = from.text();
    const char* const preset = from.text();
    const Vector3 at = vector(from);
    const auto enter = from.take<int32_t>(), exit = from.take<int32_t>();
    std::unique_ptr<Shape> shape = read_area_shape(from, at);
    if (!from.good()) return;
    CEntity& entity = *make_sounding(lists, to, name);
    auto* const area = dynamic_cast<CAreaMusicComponent*>(add_part(entity, "TRIGGER", "CAreaMusicComponent", 0.1f));
    entity.sort_parts();
    entity.start_parts();
    stand(entity, at);
    if (area) {
        area->m_preset.set(preset);
        area->use_shape(std::move(shape), 0);
        area->m_enter_change = enter < 0 ? MusicChange::kCrossFade : MusicChange(enter);
        area->m_exit_change = exit < 0 ? MusicChange::kCrossFade : MusicChange(exit);
    }
    entity.start_parts();
    entity.turn(true);
}

}  // namespace

// Left out: the sounds that it names aren't loaded (0x001B1A7C).
bool read_level_sounds(data::Bytes file, EntityLists& lists, Scenario& to) {
    data::FileReader from(file);
    from.skip(8);
    counted(from, [&] {                                              // @ 0x0019D460
        const char* const name = from.text();
        if (from.good()) to.m_sounds.emplace_back(name);
    });
    counted(from, [&] { read_placed_sound(from, lists, to); });
    counted(from, [&] { read_sound_area(from, lists, to); });
    counted(from, [&] { read_music_area(from, lists, to); });
    return from.good();
}

}  // namespace msr::game
