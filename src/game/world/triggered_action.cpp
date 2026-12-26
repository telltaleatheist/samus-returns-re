#include "game/world/triggered_action.h"

#include "game/base/memory_stream.h"
#include "game/combat/damage_source.h"

namespace msr::game {
namespace {

void take(MemoryStream& given, String& to) {
    char text[MemoryStream::kText + 1];
    given.read_text(text);
    to.set(text);
}

void take(MemoryStream& given, bool& to) {
    uint8_t is = 0;
    if (given.read(&is, 1)) to = is != 0;
}

void take(MemoryStream& given, float& to) { given.read(&to, sizeof to); }

}  // namespace

void TriggeredAction::read(MemoryStream& given) {
    take(given, m_calls_another), take(given, m_whose), take(given, m_function), take(given, m_m34);
    take(given, m_group), take(given, m_group_on);
    take(given, m_level), take(given, m_scenario), take(given, m_start_point);
    m_no_impact = false;
    if (given.has_more()) {
        take(given, m_damage), take(given, m_kills), take(given, m_m91), take(given, m_impact);
        m_no_impact = m_impact == "None";
    }
    for (bool* const each : {&m_mA8, &m_puts_back, &m_mAA})
        if (given.has_more()) take(given, *each);
    if (given.has_more()) {
        take(given, m_kind);
        m_kinds = damage_source_of(m_kind.c_str());
    }
    if (given.has_more()) take(given, m_grows);
    if (given.has_more()) take(given, m_first_damage), take(given, m_grows_for);
}

}  // namespace msr::game
