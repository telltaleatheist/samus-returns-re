#include "game/world/placed_sound.h"

#include <cmath>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "crt/random.h"
#include "game/reflection/declare.h"
#include "game/world/actor_class.h"
#include "game/world/entity.h"
#include "game/world/scenario_entities.h"
#include "game/world/sound_there.h"

namespace msr::game {

using crt::canonical;

constinit CClass CPositionalSoundComponent::s_class = a_class<CPositionalSoundComponent, CComponent>("CPositionalSoundComponent");

void CPositionalSoundComponent::declare(Declare<CPositionalSoundComponent>& d) {
    using C = CPositionalSoundComponent;
    d.field<&C::m_sound1>("sSound1", "");
    d.field<&C::m_sound2>("sSound2", "");
    d.field<&C::m_sound3>("sSound3", "");
    d.field<&C::m_sound4>("sSound4", "");
    d.field<&C::m_near>("m_fMinAtt", 2500.0f);
    d.field<&C::m_far>("m_fMaxAtt", 5000.0f);
    d.field<&C::m_volume>("m_fVol", 1.0f);
    d.field<&C::m_pitch>("m_fPitch", 1.0f);
    d.field<&C::m_every>("m_fLaunchEvery", 0.0f);
    d.field<&C::m_across>("m_fHorizontalMult", 0.0f);
    d.field<&C::m_up>("m_fVerticalMult", 0.0f);
    d.field<&C::m_repeats>("m_bLoop", true);
}

CPositionalSoundComponent::~CPositionalSoundComponent() { end_loop(); }

String& CPositionalSoundComponent::sound(int which) {
    String* const all[kSounds] = {&m_sound1, &m_sound2, &m_sound3, &m_sound4};
    return *all[which];
}

int32_t CPositionalSoundComponent::call(FunctionCall& given) {
    static const StringId kInit("InitSoundParams"), kLoop("SetLoop"), kEvery("SetLaunchEvery"), kSoundsAre("SetCandidates");
    if (!given.m30) return CComponent::call(given);
    if (given.function == kInit) {
        for (float* const each : {&m_volume, &m_pitch, &m_near, &m_far}) given.arguments.read(each, sizeof *each);
        return 1;
    }
    if (given.function == kLoop) {
        uint8_t repeats = m_repeats;
        given.arguments.read(&repeats, sizeof repeats);
        m_repeats = repeats != 0;
        return 1;
    }
    if (given.function == kEvery) return given.arguments.read(&m_every, sizeof m_every), 1;
    if (given.function != kSoundsAre) return CComponent::call(given);
    char name[MemoryStream::kText + 1];
    for (int i = 0; i < kSounds && given.arguments.has_more(); ++i) given.arguments.read_text(name), sound(i).set(name);
    return 1;
}

bool CPositionalSoundComponent::reaches(const Vector3& ear) const {
    const Vector3 at = entity->place.place();
    if (m_far * m_across < std::fabs(ear.x - at.x) || m_far * m_up < std::fabs(ear.y - at.y)) return false;
    const float x = at.x - ear.x, y = at.y - ear.y, z = at.z - ear.z;
    return !(x * x + y * y + z * z > m_far * m_far);
}

// The number drawn starts at 0 and the sounds are counted from 1: the first has two chances and the last none.
const char* CPositionalSoundComponent::draw_sound() {
    int count = 0;
    for (int i = 0; i < kSounds; ++i) count += *sound(i).c_str() != 0;
    if (!count) return "";
    const int32_t drawn = crt::divide(crt::random(), count).remainder;
    int passed = 0;
    for (int i = 0; i < kSounds; ++i)
        if (*sound(i).c_str() && ++passed >= drawn) return sound(i).c_str();
    return "";
}

uint32_t CPositionalSoundComponent::begin(const char* name, bool repeats, bool everywhere) const {
    if (!*name) return 0;
    AreaSound asked;
    asked.m_name = StringId(name), asked.m_volume = m_volume, asked.m_pitch = m_pitch, asked.m_fade_in = m_fade_in, asked.m_repeats = repeats;
    asked.m_everywhere = everywhere;
    if (!everywhere) asked.m_at = entity->place.place(), asked.m_near = m_near, asked.m_far = m_far;
    return begin_area_sound(asked);
}

uint32_t CPositionalSoundComponent::play_once() { return begin(draw_sound(), false, m_near > m_far); }

void CPositionalSoundComponent::end_loop() {
    end_area_sound(m_loop, 0);
    m_loop = 0;
}

void CPositionalSoundComponent::entered(ScenarioEntities& scenario) { scenario.m_placed_sounds.push_back(this); }

void CPositionalSoundComponent::left(ScenarioEntities& scenario) { std::erase(scenario.m_placed_sounds, this); }

void CPositionalSoundComponent::turned_off() {
    if (m_repeats) return end_loop();
    end_area_sound(m_once, 0);
    m_once = 0;
}

// Out of its reach nothing begins and no time passes.
void CPositionalSoundComponent::step(float delta) {
    if (!entity) return;
    if (!reaches(g_ear)) return end_loop();
    const Vector3 at = entity->place.place();
    const float x = at.x - g_ear.x, y = at.y - g_ear.y, z = at.z - g_ear.z;
    const float distance = canonical(std::sqrt(x * x + y * y + z * z));
    if (m_repeats) {
        if (area_sound_is_there(m_loop)) {
            move_area_sound(m_loop, at);
            if (m_far < distance) end_loop();
        } else if (m_far < m_near) {
            m_waited = canonical(m_waited - m_every);
            m_loop = begin(draw_sound(), true, true);
        } else if (m_far > distance) {
            m_loop = begin(draw_sound(), true, false);
        }
        return;
    }
    end_loop();
    if (!(m_every > 0)) return;
    m_waited = canonical(m_waited + delta);
    if (!(m_every <= m_waited)) return;
    const bool everywhere = m_near > m_far;
    if (!everywhere && !(distance <= m_far)) return;
    m_waited = canonical(m_waited - m_every);
    if (const char* const name = draw_sound(); *name) m_once = begin(name, false, everywhere);
}

}  // namespace msr::game
