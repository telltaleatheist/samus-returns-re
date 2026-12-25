#include "game/camera/animated_camera.h"

#include <bit>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/camera_component.h"
#include "game/graphics/camera_animation.h"
#include "game/graphics/scene_layers.h"
#include "game/math/ease.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/world/shared_animations.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

using crt::canonical;
using Curve = CAnimatedCameraCtrl::Curve;

Vector3 kept(const Vector3& v) { return {canonical(v.x), canonical(v.y), canonical(v.z)}; }
Vector3 sum(const Vector3& a, const Vector3& b) { return kept({a.x + b.x, a.y + b.y, a.z + b.z}); }
Vector3 way(const Vector3& from, const Vector3& to) { return kept({to.x - from.x, to.y - from.y, to.z - from.z}); }
float long_is(const Vector3& v) { return canonical(std::sqrt(canonical(v.x * v.x + v.y * v.y + v.z * v.z))); }

// @ 0x00350924
float on_curve(float share, Curve curve) {
    switch (curve) {
        case Curve::kSmooth: {
            const float twice = share * 2.0f;
            if (std::bit_cast<int32_t>(share) < 0x3F000000) return canonical(twice * share);
            return canonical((share * 4.0f - twice * share) - 1.0f);
        }
        case Curve::kEaseInOutQuadratic: return ease(share);
        case Curve::kEaseOutCubic: {                                 // @ 0x001B2734
            const float rest = share - 1.0f;
            return canonical(1.0f + rest * rest * rest);
        }
        case Curve::kEaseOutQuadratic: {                             // @ 0x00522A38
            const float rest = share - 1.0f;
            return canonical(1.0f - rest * rest);
        }
        case Curve::kEaseInQuadratic: return canonical(share * share);   // @ 0x00522878
        default: return share;
    }
}

Curve curve_of(const script::Properties& options, const StringId& name) {
    constexpr const char* kNames[] = {"Smooth", "Linear", "EaseInOutQuadratic", "EaseOutCubic", "EaseOutQuadratic", "EaseInQuadratic"};
    const std::string given = options.get(name, std::string());
    for (int i = 0; i < 6; ++i)
        if (given == kNames[i]) return Curve(i);
    return Curve::kSmooth;
}

// How wide a camera sees that sees `high`, both in degrees, on a screen of 5 by 3. @ 0x005838A0
float field_across(float high) {
    const float half = canonical(high * 0x1.921fb6p+1f * 0x1.6c16c2p-8f * 0.5f);
    return canonical(crt::f32_atan(canonical(crt::f32_tan(half) * 0x1.aaaaaap+0f)) * 2.0f * 180.0f * 0x1.45f306p-2f);
}

float straight(float share, float from, float to) {
    if (std::bit_cast<int32_t>(share) >= 0x3F800000) return to;
    return share < 0 ? from : canonical((1.0f - share) * from + to * share);
}
float by_sine(float share, float from, float to) {                   // @ 0x005229C4
    if (std::bit_cast<int32_t>(share) >= 0x3F800000) return to;
    if (share < 0) return from;
    const float sine = crt::f32_sin(share * 0x1.921fb6p+0f);
    return canonical((1.0f - sine) * from + to * sine);
}
Vector3 by_sine(float share, const Vector3& from, const Vector3& to) {   // @ 0x00522940, which goes on below 0
    if (std::bit_cast<int32_t>(share) >= 0x3F800000) return to;
    const float sine = crt::f32_sin(share * 0x1.921fb6p+0f), rest = 1.0f - sine;
    return kept({from.x * rest + to.x * sine, from.y * rest + to.y * sine, from.z * rest + to.z * sine});
}

}  // namespace

constinit CClass CCameraBoundaryCtrl::s_class = a_class<CCameraBoundaryCtrl, CCameraCtrl>("CCameraBoundaryCtrl");
constinit CClass CAnimatedCameraCtrl::s_class = a_class<CAnimatedCameraCtrl, CCameraBoundaryCtrl>("CAnimatedCameraCtrl");

void CCameraBoundaryCtrl::aim(float delta, bool jumps) {
    look_for();
    if (m_part->m_wait > 0) m_part->wait_on(*this, m_own_interp, 4.0f, delta);   // @ 0x0035BB34
    if (!jumps || !(m_part->m_wait > 0) || m_part->m_waits_for != this) return;
    m_part->m_wait = -1.0f;
    m_interp = m_part->m_current_interp = m_own_interp;
    m_part->m_interp_change = 4.0f;
}

CAnimatedCameraCtrl::CAnimatedCameraCtrl() { m_rank = 5; }
CAnimatedCameraCtrl::~CAnimatedCameraCtrl() { let_go(); }

void CAnimatedCameraCtrl::let_go() {
    delete m_animation;
    m_animation = nullptr;
}

void CAnimatedCameraCtrl::take_file(const script::Properties& options, const StringId& file) {
    static const StringId kEntity("Entity"), kByHand("ManuallyControlled"), kAtStart("StartCallback"), kAtEnd("EndCallback"), kRaw("RawChange"),
        kExitTime("ExitInterpTime"), kEnterCurve("InitInterpCurve"), kExitCurve("ExitInterpCurve"), kExitKeeps("ExitInterpStoringValues"), kFrame("IniFrame"),
        kFactor("InitInterpFactor"), kEnterTime("InitInterpTime"), kDuration("Duration"), kNextEases("ResetInterpOnPossess"), kX("AnimPosOffsetX"),
        kY("AnimPosOffsetY"), kZ("AnimPosOffsetZ");
    let_go();
    if (!options.get(kEntity, std::string()).empty()) log_once("Not ported yet: a file that moves the camera around somebody (0x00185954)");
    m_by_hand = options.get(kByHand, false);
    m_at_start = String(options.get(kAtStart, std::string()).c_str());
    m_at_end = String(options.get(kAtEnd, std::string()).c_str());
    m_goes_there = !options.get(kRaw, false);
    m_exit_time = options.number(kExitTime, -1.0f);
    m_enter_curve = curve_of(options, kEnterCurve);
    m_exit_curve = curve_of(options, kExitCurve);
    m_exit_keeps_place = options.get(kExitKeeps, false);
    const int32_t frame = options.get(kFrame, 0);
    m_enter_factor = options.number(kFactor, -1.0f);
    m_enter_time = options.number(kEnterTime, m_goes_there ? 0.5f : -1.0f);
    m_duration = options.number(kDuration, -1.0f);
    m_next_eases = options.get(kNextEases, false);
    m_offset = {options.number(kX, 0), options.number(kY, 0), options.number(kZ, 0)};
    m_file = file;
    m_animation = KeptCameraAnimation::load(g_shared_animations->resources(), file).release();
    m_which = 0;                                         // "AnimID" and the side are only asked for somebody
    m_file_time = frame > 0 ? static_cast<float>(frame) * 0x1.111112p-5f : 0.0f;   // a 30th
    m_since = 0;
    if (!m_camera || m_part->first() != this) return;
    start();
    m_from = m_now;
}

void CAnimatedCameraCtrl::play_now() {
    m_state = kPlaying;
    m_round = 0;
    m_interp = 0;
    m_pace = kAtOnce;
}

void CAnimatedCameraCtrl::start() {
    m_has_exit = m_has_next = false;
    const SubAreaState* const area = g_sub_areas ? g_sub_areas->now() : nullptr;
    m_sub_area = area ? area->m_area->m_name : StringId();
    if (!m_sub_area.empty()) g_sub_areas->keep(m_sub_area, kAllSubAreaParts, true);
    if (!m_animation) return finish();
    if (!m_goes_there) {
        play_now();
    } else {
        m_state = kGoingThere;
        m_round = 0;
        m_interp = 1.0f;
        m_pace = kByTime;
    }
    if (*m_at_start.c_str()) script::call(m_at_start.c_str());
    script::call("cutscene.OnAnimatedCameraStarted", {m_file.c_str()});
}

void CAnimatedCameraCtrl::finish() {
    if (m_loops || (m_time_of_other && !*m_at_end.c_str())) return;
    m_state = kOver;
    if (!m_sub_area.empty() && g_sub_areas) g_sub_areas->keep(m_sub_area, kAllSubAreaParts, false);
    if (*m_at_end.c_str()) script::call(m_at_end.c_str());
    if (m_animation) script::call("cutscene.OnAnimatedCameraFinished", {m_file.c_str()});
}

void CAnimatedCameraCtrl::stop() {
    if (m_state >= kOver) return;
    m_loops = m_time_of_other = false;
    finish();
}

void CAnimatedCameraCtrl::begin(CameraObject& camera) {
    if (is_over()) m_has_exit = m_has_next = false;
    m_camera = &camera;
    stand_as_camera();
    m_from = m_now;                                      // CCameraCtrl::begin already looks where to go
    CCameraCtrl::begin(camera);
    start();
    m_from = m_now;
}

void CAnimatedCameraCtrl::end() {
    if (m_state == kOver) let_go();
    m_next_moves = m_loops = m_time_of_other = false;
    CCameraCtrl::end();
}

float CAnimatedCameraCtrl::length() const {
    const float whole = m_animation ? m_animation->m_seconds : 0.0f;
    return m_duration != -1.0f && whole > m_duration ? m_duration : whole;
}

void CAnimatedCameraCtrl::look_for() {
    if (m_animation) {
        Vector3 place{0, 0, 0}, target{0, 0, 0};
        float field = m_part->m_field, roll = m_part->m_roll;
        m_animation->at(m_file_time, m_which, place, target, field, roll);
        place = sum(place, m_offset);
        target = sum(target, m_offset);
        if (m_camera) {
            const CameraView& view = *m_camera->m_object.m_view;
            m_wanted.position = sum(placed(turn_by(view.m_carrier_angles), place), view.m_carrier);
        }
        const Vector3 ahead = way(place, target);
        const float by = canonical(1.0f / canonical(long_is(ahead) + 0x1.a36e2ep-14f));   // 0.0001
        m_wanted.direction = kept({ahead.x * by, ahead.y * by, ahead.z * by});
        m_wanted.field = field_across(canonical(field * 180.0f * 0x1.45f306p-2f));
        m_wanted.roll = roll;
        m_wanted.depth = long_is(ahead);
    }
    const float all = length();
    if (m_exit_time > 0 && !crt::gt_or_nan(canonical(all - m_exit_time), m_file_time)) {
        if (m_exit_keeps_place && !m_has_exit) {
            m_has_exit = true;
            m_exit_from = m_now;
        }
        if (!m_has_next) {
            if (m_next_eases) m_part->ease_all();
            // FIX (A): when none is left while they look, the original reads through null.
            CCameraCtrl* next = m_part->next();
            while (next) {
                next->aim(0, true);
                CCameraCtrl* const then = next->is_over() ? m_part->next() : next;
                if (then == next) break;
                next = then;
            }
            if (next) {
                next->aim(0, true);
                m_has_next = !m_next_moves;
                m_next = next->m_wanted;
            }
        }
        const float share = on_curve(canonical(1.0f - canonical(canonical(all - m_file_time) / m_exit_time)), m_exit_curve);
        const CameraStand from = m_exit_keeps_place ? m_exit_from : m_wanted;
        m_wanted = {by_sine(share, from.position, m_next.position), by_sine(share, from.direction, m_next.direction), by_sine(share, from.field, m_next.field),
                    by_sine(share, from.roll, m_next.roll), by_sine(share, from.depth, m_next.depth)};
    } else if (m_enter_time > 0 && !crt::gt_or_nan(m_since, m_enter_time)) {
        const float share = on_curve(canonical(1.0f - canonical(m_since / m_enter_time)), m_enter_curve);   // of where it was
        m_wanted = {kept(along(m_wanted.position, m_from.position, share)), kept(along(m_wanted.direction, m_from.direction, share)),
                    straight(share, m_wanted.field, m_from.field), straight(share, m_wanted.roll, m_from.roll), straight(share, m_wanted.depth, m_from.depth)};
    }
}

void CAnimatedCameraCtrl::step(float delta) {
    const float all = length();
    if (!m_by_hand) {
        m_since = canonical(m_since + delta);
        if (!m_time_of_other) {
            m_file_time = canonical(m_file_time + delta);
            if (m_loops && m_file_time >= all) m_file_time = canonical(m_file_time - all);
        }
    }
    if (m_enter_time > 0) play_now();
    if (m_state == kGoingThere) {
        m_interp = canonical(m_since * m_enter_factor);
        if (m_interp <= 0) m_interp = 1.0f;
        if (std::fabs(m_now.field - m_wanted.field) < 1.0f && std::fabs(m_now.roll - m_wanted.roll) < 1.0f && long_is(way(m_wanted.position, m_now.position)) < 20.0f &&
            long_is(way(m_wanted.direction, m_now.direction)) < 0x1.99999ap-3f)
            play_now();
        if (!m_by_hand && (!m_animation || m_file_time >= all)) finish();
    } else if (m_state == kPlaying && !m_by_hand && (!m_animation || m_file_time >= all)) {
        finish();
    }
    CCameraCtrl::step(delta);
}

}  // namespace msr::game
