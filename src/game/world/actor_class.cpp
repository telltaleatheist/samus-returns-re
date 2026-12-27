#include "game/world/actor_class.h"

#include <cstring>

#include "game/data/file_reader.h"
#include "game/reflection/declare.h"
#include "game/reflection/read_value.h"
#include "game/world/actor_class_parts.h"

namespace msr::game {
namespace {

void read_names(data::FileReader& from, List<StringId>* names) {
    const auto count = from.take<int32_t>();
    if (count > 0 && static_cast<size_t>(count) <= from.left()) names->reserve(static_cast<uint32_t>(count));
    for (int32_t i = 0; i < count; ++i) {
        const StringId name(from.text());
        if (!from.good()) return;
        names->append(name);
    }
}

}  // namespace

void PartCall::read(data::FileReader& from, const StringId& part) {
    name = StringId(from.text());
    lasts = from.flag();
    skipped = from.flag();
    arguments = std::make_unique<NamedValues>();
    if (!arguments->read(from, false)) from.spoil();   // FIX (A): the original goes on, out of step
    start = 0;
    call.part = part;
    call.function = name;
    call.arguments.write(arguments->values());
    call.arguments.move_to(0);
    call.from = this;
    call.m30 = true;
}

constinit CClass CCharClassComponent::s_class = a_class<CCharClassComponent, CTypedObject>("CCharClassComponent");
void CCharClassComponent::declare(Declare<CCharClassComponent>&) {}   // @ 0x0035DF8C

void CCharClassComponent::read(data::FileReader& from) {
    m14 = from.take<int32_t>();
    const auto per_second = from.take<float>();
    interval = per_second == 0.0f || per_second == -1.0f ? per_second : 1.0f / per_second;
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i)
        calls.emplace_back().read(from, name);
    read_settings(from);
    after_reading();
}

void CCharClassComponent::read_settings(data::FileReader& from) {
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) {
        const StringId setting(from.text());
        const char letter = setting_letter(from.text());
        if (!letter) continue;
        const Value value = read_value(from, letter);
        if (from.good()) set_by_name(*this, setting, value);
    }
}

constinit CClass CCharClass::s_class = a_class<CCharClass, CTypedObject>("CCharClass");
void CCharClass::declare(Declare<CCharClass>&) {}   // @ 0x00248FCC

CCharClass::~CCharClass() {
    for (auto* node = groups.first(); node; node = node->next) delete node->value;
}

bool CCharClass::read(data::Bytes file) {
    data::FileReader from(file);
    from.skip(8);   // "MSAD" and the version, which the original doesn't look at
    name = StringId(from.text());
    model.set(from.text());
    mE4 = from.flag();
    mE8 = from.take<float>();
    mEC = from.take<float>();
    mF0 = from.take<float>();
    scale = from.take<float>();
    mF8 = from.take<float>();
    mFC = from.take<Vector3>();
    m108 = from.take<float>();
    from.flag();
    stored = from.take<int32_t>();
    m110 = from.take<int32_t>();
    is_stored = from.flag();
    m115 = from.flag();
    m116 = from.flag();
    not_enemy = std::strcmp(from.text(), "Enemies") != 0;
    m_ai_goes_on = from.flag();
    read_names(from, &needs);
    read_names(from, &m9C);
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) {
        const StringId part(from.text()), component(from.text());
        if (!from.good()) break;
        std::unique_ptr<CCharClassComponent> made = make_part(component.c_str());
        made->name = part;
        made->component = component;
        made->read(from);
        parts.push_back(std::move(made));
    }
    const auto group_count = from.take<int32_t>();
    for (int32_t i = 0; i < group_count && from.good(); ++i) {
        const StringId group(from.text());
        if (!from.good()) break;
        if (!groups.find(group)) groups.add(group, new ActionGroup(group));
        groups.find(group)->value->read(from, name);
    }
    if (from.good() && from.left()) {   // only when the caller asks for them, and the only one, 0x001840E4, does
        const auto sound_count = from.take<int32_t>();
        for (int32_t i = 0; i < sound_count && from.good(); ++i) {
            sounds.emplace_back(from.text());
            from.flag();
        }
    }
    return from.good();
}

}  // namespace msr::game
