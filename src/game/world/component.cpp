#include "game/world/component.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "game/reflection/declare.h"
#include "game/world/entity.h"

namespace msr::game {
namespace {

using Text = std::array<char, MemoryStream::kText + 1>;

// As 0x001D1054 reads it. What isn't there stays 0.
Value read_value(MemoryStream& from, char letter, Text& text) {
    const auto take = [&from]<class T>(T value) {
        from.read(&value, sizeof value);
        return value;
    };
    switch (letter) {
        case 'i': return take(int32_t{0});
        case 'b': return take(uint8_t{0}) != 0;
        case 's': from.read_text(text.data()); return text.data();
        case 'v': return take(Vector3{0, 0, 0});
        default: return take(0.0f);
    }
}

}  // namespace

void log_once(const std::string& text) {
    static std::set<std::string> said;
    if (said.insert(text).second) std::fprintf(stderr, "%s\n", text.c_str());
}

constinit CClass CComponent::s_class = a_class<CComponent, CTypedObject>("CComponent");

// @ 0x00249920
void CComponent::declare(Declare<CComponent>& d) {
    d.property<&CComponent::enabled, &CComponent::enable>("bEnabled", true);
}

CComponent::~CComponent() {
    if (settings_are_its_own) delete settings;
}

void CComponent::take_settings(CCharClassComponent* given, bool its_own) {
    settings = given;
    settings_are_its_own = its_own;
    entity = nullptr;
    CComponent::renew();
}

void CComponent::renew() {
    order = settings->m14;
    interval = m14 = settings->interval;
}

void CComponent::set_params(MemoryStream& given) { given.move_to(0); }
void CComponent::set_scenario_params(MemoryStream& given) { given.move_to(0); }
void CComponent::set_trigger_params(MemoryStream& given) { given.move_to(0); }

bool CComponent::enabled() const { return is_enabled && entity && entity->on && entity->in_play(); }

void CComponent::enable(bool on) {
    if (is_enabled == on) return;
    is_enabled = on;
    if (entity && entity->on && entity->in_play()) on ? turned_on() : turned_off();
}

int32_t CComponent::call(FunctionCall& given) {
    static const StringId kSetParams("SetParams"), kSetScenarioParams("SetScenarioParams"), kSetTriggerParams("SetAABBTriggerScenarioParams"),
        kPreBeginPlay("PreBeginPlay"), kBeginPlay("BeginPlay"), kSetEnabled("SetEnabled"), kDrawDebug("DrawDebug"), kCharClass("CharClass"),
        kSetValue("SetValue");
    const StringId& name = given.function;
    MemoryStream& values = given.arguments;
    if (name == kSetParams) {
        set_params(values);
    } else if (name == kSetScenarioParams) {
        set_scenario_params(values);
    } else if (name == kSetTriggerParams) {
        set_trigger_params(values);
    } else if (name == kPreBeginPlay) {
        pre_begin_play();
    } else if (name == kBeginPlay) {
        begin_play();
    } else if (name == kSetEnabled) {
        uint8_t on = 0;
        values.read(&on, 1);
        enable(on != 0);
    } else if (name == kDrawDebug) {
        uint8_t draws = draws_debug;
        if (!given.m30) {
            values.write(&draws, 1);
            return 1;
        }
        values.move_to(0);
        if (!values.read(&draws, 1)) return 0;
        draws_debug = draws != 0;
    } else if (name == kCharClass && !given.m30) {
        const char* const text = entity && entity->actor_class ? entity->actor_class->name.c_str() : "";
        values.write(text, static_cast<uint32_t>(std::strlen(text)) + 1);
    } else if (name == kSetValue) {
        set_value(values);
    } else {
        return 2;
    }
    return 1;
}

void CComponent::set_value(MemoryStream& given) {
    Text name, text;
    given.read_text(name.data());
    const StringId field_name(name.data());
    const CClass* const own = get_class();
    if (const Field* const field = own ? own->field(field_name) : nullptr)
        set_by_name(*this, field_name, read_value(given, letter_of(field->initial), text));
}

UnportedComponent::UnportedComponent(const StringId& component) {
    log_once(std::string("A part that does nothing yet, as its component isn't ported: ") + component.c_str());
}

int32_t UnportedComponent::call(FunctionCall& given) {
    log_once(std::string("A call that does nothing yet, as its component isn't ported: ") + settings->component.c_str() + "." + given.function.c_str());
    return 1;
}

bool call_function(CTypedObject& object, const StringId& name, MemoryStream& given) {
    const CClass* const own = object.get_class();
    const Function* const function = own ? own->function(name) : nullptr;
    if (!function) return false;
    if (function->told) {
        function->told(object, given);
        return true;
    }
    const std::string_view letters = function->letters;
    std::vector<Text> texts(letters.size());
    std::vector<Value> values;
    given.move_to(0);
    for (size_t i = 0; i < letters.size(); ++i) values.push_back(read_value(given, letters[i], texts[i]));
    function->call(object, values.data());
    return true;
}

}  // namespace msr::game
