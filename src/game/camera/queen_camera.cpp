#include "game/camera/queen_camera.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

#include "crt/arm_float.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/easing.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/math/interpolate.h"
#include "game/math/matrix.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/model_joint.h"
#include "game/world/queen_ai.h"
#include "game/world/shared_animations.h"

namespace msr::game {
namespace {

using crt::canonical;

const char* const kCurve = "s";
constexpr float kMouth = CQueenAIComponent::kMouthAhead;

Vector3 kept(const Vector3& v) { return {canonical(v.x), canonical(v.y), canonical(v.z)}; }
Vector3 sum(const Vector3& a, const Vector3& b) { return kept({a.x + b.x, a.y + b.y, a.z + b.z}); }
float held(float x, float low, float high) { return x <= low ? low : x >= high ? high : x; }

struct View {
    Vector3 at, way;
    void go(const View& to, float share) { at = kept(along(at, to.at, share)), way = kept(along(way, to.way, share)); }
};

// Where it stands and looks, from a place level with her mouth. She is at the back of the room, or ahead.
struct Places {
    float from, over;                                // Samus goes away from where she was: so far that it begins to turn, and until it has
    float plus;                                      // it is at least so far beyond her mouth
    View near, far;
};
constexpr Places kBack{100, 700, 250, {{617.5f, -86.77f, 1104.96f}, {-0.61f, 0.2f, -0.77f}}, {{50, -100, 1097.76f}, {-0.17f, -0.08f, -0.98f}}};
constexpr Places kAhead{310, 310, 0, {{522, -5.77f, 855.94f}, {-0.48f, 0.08f, -0.87f}}, {{-36.71f, -42.93f, 1577.91f}, {-0.28f, 0.18f, -0.94f}}};
constexpr View kHigh{{522, -5.77f, 855.94f}, {-0.48f, 0.28f, -0.87f}};   // Samus is high up

}  // namespace

constinit CClass CQueenGrappleCameraCtrl::s_class = a_class<CQueenGrappleCameraCtrl, CCameraCtrl>("CQueenGrappleCameraCtrl");

namespace {

void hurry(CCameraComponent& part) {
    part.m_other_interp = part.m_current_interp = 4.0f;
    part.m_other_interp_for = 1.0f;
}

}  // namespace

void CQueenGrappleCameraCtrl::begin(CameraObject& camera) {
    m_file = g_shared_animations ? KeptCameraAnimation::load(g_shared_animations->resources(), StringId("actors/characters/morphball/cameras/queeninside.bccam")) : nullptr;
    hurry(*m_part);
    m_is_over = false;
    if (const CEntity* const her = game_entities().m_player.get()) m_from = her->place.place();
    script::call("CurrentScenario.SetLowModelsVisibility", {false});
    CCameraCtrl::begin(camera);
}

void CQueenGrappleCameraCtrl::end() {
    CCameraCtrl::end();
    script::call("CurrentScenario.SetLowModelsVisibility", {true});
    hurry(*m_part);
    m_file = nullptr;
    m_wanted.field = m_part->m_field;
    m_wanted.roll = m_part->m_roll;
}

// FIX (A): once the last of those behind it ends as it is asked, that one is left out; the original reads on through null.
void CQueenGrappleCameraCtrl::take_field() {
    constexpr float kBelow = -273.4f, kStill = 300, kHigher = 250, kPart = 0x1.b4e81cp-9f, kInside = 200;   // one in 300
    CCameraCtrl::take_field();
    if (!m_part) return;
    const CEntity *const her = game_entities().m_player.get(), *const queen = m_queen.get();
    const auto* const ai = queen ? dynamic_cast<const CQueenAIComponent*>(queen->way(Way::kAI)) : nullptr;
    if (!her || !ai) {
        m_is_over = true;
        return;
    }
    const bool is_ahead = ai->m_ahead == 1;
    const Places& its = is_ahead ? kAhead : kBack;
    const Vector3 there = queen->place.place(), here = her->place.place();
    if (is_ahead) m_from.x = canonical(there.x + kMouth);
    const float least = canonical(there.x + canonical(kMouth + its.plus));
    const Vector3 mouth{here.x > least ? here.x : least, canonical(there.y + kBelow), here.z};
    const auto from_there = [&mouth](const View& view) { return View{sum(mouth, view.at), view.way}; };
    View view = from_there(its.near);
    CameraStand stand{{}, {}, m_part->m_field, m_part->m_roll, wanted_depth()};
    const auto rest_goes = [&stand](const CameraStand& to, float share) {
        stand.field = interpolate(stand.field, to.field, share);
        stand.roll = interpolate(stand.roll, to.roll, share);
        stand.depth = interpolate(stand.depth, to.depth, share);
    };

    if (ai->m_ahead == 0) {
        const float gone = held(canonical(here.x - canonical(m_from.x + its.from)), 0, its.over);
        if (gone > 0) {
            const float share = follow_curve(canonical(gone / its.over), kCurve);
            view.go(from_there(its.far), share);
            CCameraCtrl* next = m_part->next();
            for (CCameraCtrl* asked = nullptr; next && next != asked;) {
                asked = next;
                asked->aim(0, true);
                if (asked->is_over()) next = m_part->next();
            }
            if (next) {
                next->aim(0, true);
                view.go({next->m_wanted.position, next->m_wanted.direction}, share);
                rest_goes(next->m_wanted, share);
            }
        }
    } else if (is_ahead && ai->is_in_pull()) {
        view = {{canonical(canonical(there.x + canonical(kMouth + kStill)) + its.far.at.x), canonical(mouth.y + its.far.at.y), canonical(mouth.z + its.far.at.z)}, its.far.way};
    } else if (is_ahead) {
        if (const float above = canonical(here.y - mouth.y); std::bit_cast<int32_t>(above) > std::bit_cast<int32_t>(kHigher))
            view.go(from_there(kHigh), follow_curve(canonical(held(canonical(above - kHigher), 0, kStill) * kPart), kCurve));
        if (const float gone = canonical(here.x - m_from.x); gone > 0) view.go(from_there(its.far), follow_curve(held(canonical(gone / its.over), 0, 1), kCurve));
    }

    if (const auto* const ball = dynamic_cast<const CMorphBallMovement*>(her->way(Way::kMorphBallMovement)); ball && ball->is_inside_queen()) {
        constexpr float kSeconds = 0x1.111112p-1f;   // 16 frames
        m_from.x = canonical(there.x + canonical(kMouth + kInside));
        CameraStand inside = m_wanted;
        look_inside(*her, inside);
        const CAnimationComponent* const plays = animation_of(*her);
        const float share = follow_curve(held(canonical((plays ? plays->seconds_in("FullBody") : 0.0f) / kSeconds), 0, 1), kCurve);
        view.go({inside.position, inside.direction}, share);
        rest_goes(inside, share);
    }
    stand.position = view.at, stand.direction = view.way;
    m_wanted = stand;
}

void CQueenGrappleCameraCtrl::look_inside(const CEntity& ball, CameraStand& stand) {
    static const StringId kFloor("DC_Floor");
    constexpr Vector3 kTurned{0, std::numbers::pi_v<float> / 2, 0};
    const CAnimationComponent* const plays = animation_of(ball);
    Vector3 place{0, 0, 0}, target{0, 0, 0};
    float field = m_part->m_field, roll = m_part->m_roll;
    if (m_file) m_file->at(plays ? plays->seconds_in("FullBody") : 0.0f, 0, place, target, field, roll);
    const bool has_model = ball.way(Way::kModelUpdater);
    if (plays) place = msr::turned(place, kTurned), target = msr::turned(target, kTurned);
    if (has_model && (!plays || !action_has(ball, "Camera Ignore DC_Floor Offset Update"))) place_of_joint(ball, kFloor, &m_floor);
    if (plays || has_model) place = sum(place, m_floor), target = sum(target, m_floor);
    stand.position = place;
    if (m_camera) {
        const CameraView& view = *m_camera->m_object.m_view;
        stand.position = sum(placed(turn_by(view.m_carrier_angles), place), view.m_carrier);
    }
    const Vector3 ahead = kept({target.x - place.x, target.y - place.y, target.z - place.z});
    const float far = canonical(std::sqrt(canonical(ahead.x * ahead.x + ahead.y * ahead.y + ahead.z * ahead.z)));
    const float by = canonical(1.0f / canonical(far + 0x1.a36e2ep-14f));   // 0.0001
    stand.direction = kept({ahead.x * by, ahead.y * by, ahead.z * by});
    stand.field = field_across(canonical(canonical(field * 180.0f) * 0x1.45f306p-2f));
    stand.roll = roll;
    stand.depth = far;
}

}  // namespace msr::game
