#include "game/world/area_components.h"

#include "game/reflection/declare.h"

namespace msr::game {
namespace {

constexpr Choices<MusicChange>::Choice kChangeNames[] = {{"DEFAULT", MusicChange::kDefault}, {"CROSS_FADE", MusicChange::kCrossFade}};
constexpr Choices<MusicChange> kChanges{kChangeNames, MusicChange::kNone};
constexpr float kNear = 500, kFar = 2000;            // of the sounds on the way in and out

}  // namespace

constinit CClass CAreaMusicComponent::s_class = a_class<CAreaMusicComponent, CColliderTriggerComponent>("CAreaMusicComponent");
constinit CClass CAreaSoundComponent::s_class = a_class<CAreaSoundComponent, CColliderTriggerComponent>("CAreaSoundComponent");

void CAreaMusicComponent::declare(Declare<CAreaMusicComponent>& d) {
    using C = CAreaMusicComponent;
    d.field<&C::m_enter_fade_in>("m_fEnterFadeIn", 0.0f);
    d.field<&C::m_enter_fade_out>("m_fEnterFadeOut", 0.0f);
    d.field<&C::m_exit_fade_in>("m_fExitFadeIn", 0.0f);
    d.field<&C::m_exit_fade_out>("m_fExitFadeOut", 0.0f);
    d.field<&C::m_preset>("sPreset", "");
    d.choice<&C::m_enter_change, kChanges>("iEnterFadeType", "DEFAULT");
    d.choice<&C::m_exit_change, kChanges>("iExitFadeType", "DEFAULT");
}

void CAreaMusicComponent::comes_in(CEntity&, const Vector3&) {
    if (!entity->is_going) begin_area_music(m_preset, m_enter_change);
}

void CAreaMusicComponent::goes_out(CEntity&, const Vector3*) {
    if (!entity->is_going) end_area_music();
}

void CAreaSoundComponent::declare(Declare<CAreaSoundComponent>& d) {
    using C = CAreaSoundComponent;
    d.field<&C::m_loop_sound>("m_sLoopSound", "");
    d.field<&C::m_enter_sound>("m_sOnEnterSound", "");
    d.field<&C::m_exit_sound>("m_sOnExitSound", "");
    d.field<&C::m_volume>("m_fVol", 1.0f);
    d.field<&C::m_pitch>("m_fPitch", 1.0f);
    d.field<&C::m_fade_in>("fFadeIn", 1.0f);
    d.field<&C::m_fade_out>("fFadeOut", 1.0f);
}

uint32_t CAreaSoundComponent::play(const StringId& name, const Vector3& at, float near, float far, float fade_in, bool repeats) const {
    if (name.empty()) return 0;
    AreaSound asked;
    asked.m_name = name, asked.m_at = at, asked.m_volume = m_volume, asked.m_pitch = m_pitch;
    asked.m_near = near, asked.m_far = far, asked.m_fade_in = fade_in, asked.m_repeats = repeats;
    return begin_area_sound(asked);
}

// The one that repeats is heard from the middle, as loud all over the area.
void CAreaSoundComponent::comes_in(CEntity& who, const Vector3&) {
    if (entity->is_going) return;
    play(m_enter_sound, who.place.place(), kNear, kFar, 0, false);
    if (m_loop_sound.empty()) return;
    const Vector2 all = size();
    const float wider = all.x > all.y ? all.x : all.y, widest = 0 < wider ? wider : 0;   // no number is 0 wide
    m_loop = play(m_loop_sound, entity->place.place(), widest, widest, m_fade_in, true);
}

void CAreaSoundComponent::goes_out(CEntity& who, const Vector3*) {
    if (entity->is_going) return;
    play(m_exit_sound, who.place.place(), kNear, kFar, 0, false);
    if (!m_loop) return;
    end_area_sound(m_loop, m_fade_out);
    m_loop = 0;
}

}  // namespace msr::game
