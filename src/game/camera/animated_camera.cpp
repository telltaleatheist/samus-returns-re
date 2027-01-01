#include "game/camera/animated_camera.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <string>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/camera_component.h"
#include "game/engine/game_steps.h"
#include "game/graphics/camera_animation.h"
#include "game/graphics/held_model.h"
#include "game/graphics/scene_layers.h"
#include "game/math/ease.h"
#include "game/math/matrix.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/resource/model_file.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/interpolation_component.h"
#include "game/world/model_component.h"
#include "game/world/model_joint.h"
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

float straight(float share, float from, float to) {
    if (std::bit_cast<int32_t>(share) >= 0x3F800000) return to;
    return share < 0 ? from : canonical((1.0f - share) * from + to * share);
}
// Which of the file's cameras has that name, or -1. @ 0x001BE2F4
int32_t camera_named(const KeptCameraAnimation* animation, const char* name) {
    if (!animation || !animation->m_file) return -1;
    const std::vector<resource::MovedCamera>& cameras = animation->m_file->cameras();
    const auto its = std::ranges::find_if(cameras, [name](const resource::MovedCamera& each) { return !std::strcmp(each.name, name); });
    return its == cameras.end() ? -1 : static_cast<int32_t>(its - cameras.begin());
}

}  // namespace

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

float field_across(float high) {
    const float half = canonical(high * 0x1.921fb6p+1f * 0x1.6c16c2p-8f * 0.5f);
    return canonical(crt::f32_atan(canonical(crt::f32_tan(half) * 0x1.aaaaaap+0f)) * 2.0f * 180.0f * 0x1.45f306p-2f);
}

constinit CClass CAnimatedCameraCtrl::s_class = a_class<CAnimatedCameraCtrl, CCameraBoundaryCtrl>("CAnimatedCameraCtrl");

CAnimatedCameraCtrl::CAnimatedCameraCtrl() { m_rank = 5; }
CAnimatedCameraCtrl::~CAnimatedCameraCtrl() { let_go(); }

void CAnimatedCameraCtrl::let_go() {
    delete m_animation;
    m_animation = nullptr;
}

void CAnimatedCameraCtrl::take_file(const script::Properties& options, const StringId& file, CEntity* around, const CameraCalls& calls) {
    static const StringId kEntity("Entity"), kByHand("ManuallyControlled"), kAtStart("StartCallback"), kAtEnd("EndCallback"), kRaw("RawChange"),
        kExitTime("ExitInterpTime"), kEnterCurve("InitInterpCurve"), kExitCurve("ExitInterpCurve"), kExitKeeps("ExitInterpStoringValues"), kFrame("IniFrame"),
        kFactor("InitInterpFactor"), kEnterTime("InitInterpTime"), kDuration("Duration"), kNextEases("ResetInterpOnPossess"), kX("AnimPosOffsetX"),
        kY("AnimPosOffsetY"), kZ("AnimPosOffsetZ"), kBoundaries("UseBoundaries"), kEar("SoundListener");
    let_go();
    if (const std::string name = options.get(kEntity, std::string()); !around && !name.empty()) around = game_entities().find(StringId(name.c_str()), EntityLists::kAsScripts);
    m_keeps_to_region = options.get(kBoundaries, true) && around;
    m_by_hand = options.get(kByHand, false);
    m_at_start = String(options.get(kAtStart, std::string()).c_str());
    m_at_end = String(options.get(kAtEnd, std::string()).c_str());
    m_first = calls.at_start, m_then = calls.at_end;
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
    m_ear = Ear(options.get(kEar, 1));
    m_offset = {options.number(kX, 0), options.number(kY, 0), options.number(kZ, 0)};
    m_file = file;
    m_animation = KeptCameraAnimation::load(g_shared_animations->resources(), file).release();
    m_around = EntityHandle(around);
    m_turn = {0, 0, 0};
    m_which = 0;
    if (around) take_side(options, *around);
    m_file_time = frame > 0 ? static_cast<float>(frame) * 0x1.111112p-5f : 0.0f;   // a 30th
    m_since = 0;
    if (!m_camera || m_part->first() != this) return;
    start();
    m_from = m_now;
}

// By the camera's name; else the side that somebody looks to chooses.
// FIX (A): without a model part or a file the original reads through null. docs/fixes.md
void CAnimatedCameraCtrl::take_side(const script::Properties& options, CEntity& around) {
    static const StringId kCamera("AnimID"), kOtherSide("InvertSide"), kOtherWay("InvertAng");
    constexpr float kQuarter = 0x1.921fb6p+0f;                       // at 0x001867F4, 0x001867F0
    if (auto* const model = dynamic_cast<CModelUpdaterComponent*>(around.way(game::Way::kModelUpdater)); model && model->m_held) model->m_held->step_at_once(0, false);
    const std::string given = options.get(kCamera, std::string());
    const bool left = given.empty() && crt::le_or_nan(around.place.matrix().rows[0][2], 0.0f) != options.get(kOtherSide, false);
    const bool other_way = options.get(kOtherWay, false);
    const int32_t which = camera_named(m_animation, !given.empty() ? given.c_str() : left ? "CameraLeft" : "CameraRight");
    m_which = which < 0 ? 0 : static_cast<uint32_t>(which);
    if (which >= 0) m_turn.y = left == other_way ? kQuarter : -kQuarter;
    else if (other_way) m_turn.y = -kQuarter;
}

void CAnimatedCameraCtrl::forget_ground() {
    m_stays = false;
    m_ground = {0, 0, 0};
    m_action = StringId();
}

// Where it stands, as its action has it, for as long as it does the same.
void CAnimatedCameraCtrl::find_ground(CEntity& around) {
    static const StringId kFloor("DC_Floor");
    constexpr const char* kWhole = "FullBody";
    const CAnimationComponent* const its = animation_of(around);
    if (!its) {
        place_of_joint(around, kFloor, &m_ground);
        return;
    }
    const Action* const action = its->action_in(kWhole);
    const StringId name = action ? action->name : StringId();
    if (m_action.empty()) m_action = name;
    if (m_stays) return;
    if (m_action != name) {
        m_stays = true;
    } else if (!action_has(around, "Camera Ignore DC_Floor Offset Update")) {
        Matrix joint = scale_matrix(1, 1, 1);
        its->joint_in(its->seconds_in(kWhole), action, kFloor, &joint);
        m_ground = {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
    }
}

void CAnimatedCameraCtrl::play_now() {
    m_state = kPlaying;
    m_round = 0;
    m_interp = 0;
    m_pace = kAtOnce;
}

void CAnimatedCameraCtrl::start() {
    m_has_exit = m_has_next = false, m_last_push_share = 0.01f;
    forget_ground();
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
    if (m_first) std::exchange(m_first, nullptr)();
    script::call("cutscene.OnAnimatedCameraStarted", {m_file.c_str()});
}

void CAnimatedCameraCtrl::finish() {
    if (m_loops || (m_time_of_other && !*m_at_end.c_str())) return;
    m_state = kOver;
    if (!m_sub_area.empty() && g_sub_areas) g_sub_areas->keep(m_sub_area, kAllSubAreaParts, false);
    if (*m_at_end.c_str()) script::call(m_at_end.c_str());
    if (m_then) std::exchange(m_then, nullptr)();
    if (m_animation) script::call("cutscene.OnAnimatedCameraFinished", {m_file.c_str()});
}

void CAnimatedCameraCtrl::stop() {
    if (m_state >= kOver) return;
    m_loops = m_time_of_other = false;
    finish();
}

void CAnimatedCameraCtrl::begin(CameraObject& camera) {
    if (is_over()) {
        m_has_exit = m_has_next = false, m_last_push_share = 0.01f;
        forget_ground();
    }
    m_camera = &camera;
    stand_as(camera);
    m_from = m_now;                                      // CCameraCtrl::begin already looks where to go
    if (const CEntity* const player = game_entities().m_player.get()) m_followed = m_wants_to_follow = seen_place(*player);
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
        place = msr::turned(sum(place, m_offset), m_turn);
        target = msr::turned(sum(target, m_offset), m_turn);
        if (CEntity* const around = m_around.get()) find_ground(*around);
        place = sum(place, m_ground);
        target = m_target = sum(target, m_ground);
        if (m_camera) {
            const CameraView& view = *m_camera->m_object.m_view;
            m_wanted.position = sum(placed(turn_by(view.m_carrier_angles), place), view.m_carrier);
        }
        if (const CEntity* const player = game_entities().m_player.get()) m_followed = m_wants_to_follow = seen_place(*player);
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

void CAnimatedCameraCtrl::look_at_followed(bool jumps) {
    if (m_stands_still) return;
    const auto go_there = [this] { m_now.position = m_wanted.position, m_now.direction = m_wanted.direction; };
    if (jumps) go_there();
    if (Vector3 target = m_followed; m_keeps_to_region) keep_inside(target);
    if (jumps) go_there();
    m_last_wanted = m_wanted.position;
}

void CAnimatedCameraCtrl::step(float delta) {
    static const StringId kSpeed("Anim Speed"), kTimes("Speed Multiplier");
    const float all = length();
    if (!m_by_hand) {
        const CEntity* const around = m_around.get();
        const CAnimationComponent* const its = around ? animation_of(*around) : nullptr;
        float times = 1.0f;
        if (its) its->tag_number(kSpeed, kTimes, &times);
        const float passes = canonical(its && its->m_back ? -(delta * times) : delta * times);
        m_since = canonical(m_since + passes);
        if (m_time_of_other) {
            if (its) m_file_time = its->seconds_in("FullBody");
        } else {
            m_file_time = canonical(m_file_time + passes);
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
    CCameraBoundaryCtrl::step(delta);
}

}  // namespace msr::game
