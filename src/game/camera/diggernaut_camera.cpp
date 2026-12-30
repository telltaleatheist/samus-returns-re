#include "game/camera/diggernaut_camera.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/camera/camera_component.h"
#include "game/collision/collider.h"
#include "game/engine/easing.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/math/interpolate.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ball_movement.h"
#include "game/world/diggernaut_ai.h"
#include "game/world/entity_lists.h"

namespace msr::game {
namespace {

using crt::canonical;

struct View {
    Vector3 at, way;
};

// As the original asks some of them: of the bits.
bool is_under(float a, float b) { return std::bit_cast<int32_t>(a) < std::bit_cast<int32_t>(b); }

View between(const View& a, const View& b, float share) {
    const auto kept = [](const Vector3& v) { return Vector3{canonical(v.x), canonical(v.y), canonical(v.z)}; };
    return {kept(along(a.at, b.at, share)), kept(along(a.way, b.way, share))};
}

}  // namespace

constinit CClass CManicMinerBotStunCameraCtrl::s_class = a_class<CManicMinerBotStunCameraCtrl, CCameraCtrl>("CManicMinerBotStunCameraCtrl");

void CManicMinerBotStunCameraCtrl::watch(CEntity* machine) {
    m_machine = EntityHandle(machine);
    if (const auto* const ai = machine ? dynamic_cast<const CManicMinerBotAIComponent*>(machine->way(game::Way::kAI)) : nullptr) m_lost_right = ai->m_lost_right, m_lost_left = ai->m_lost_left;
}

void CManicMinerBotStunCameraCtrl::begin(CameraObject& camera) {
    m_is_over = false;
    m_next_share = m_for = m_share = 0;
    m_goes_to = m_wanted.position = camera.m_object.place();
    m_looks_to = m_wanted.direction = camera.m_object.m_view->m_ahead;
    CCameraCtrl::begin(camera);
}

void CManicMinerBotStunCameraCtrl::end() {
    constexpr float kInterp = 4.0f, kFor = 2.0f;
    CCameraCtrl::end();
    m_part->m_other_interp = m_part->m_current_interp = kInterp;
    m_part->m_other_interp_for = kFor;
    m_wanted.field = m_part->m_field;
    m_wanted.roll = m_part->m_roll;
    m_is_over = false;
}

void CManicMinerBotStunCameraCtrl::aim(float delta, bool jumps) {
    constexpr float kGoes = 0.02f, kTurns = 0.05f;
    m_for = canonical(m_for + delta);
    CCameraCtrl::aim(delta, jumps);
    const auto nearer = [delta](float& from, float to, float by) { from = interpolate(from, to, canonical(canonical(std::fabs(canonical(from - to)) * delta) * by)); };
    nearer(m_wanted.position.x, m_goes_to.x, kGoes), nearer(m_wanted.position.y, m_goes_to.y, kGoes), nearer(m_wanted.position.z, m_goes_to.z, kGoes);
    nearer(m_wanted.direction.x, m_looks_to.x, kTurns), nearer(m_wanted.direction.y, m_looks_to.y, kTurns), nearer(m_wanted.direction.z, m_looks_to.z, kTurns);
}

// Without arms: while she rolls along the ring. Else: the nearer she is to the machine, and to a place somewhat below its head.
float CManicMinerBotStunCameraCtrl::find_share(const CEntity& her, const CEntity& machine, bool both) const {
    if (both) {
        constexpr float kGrows = 0.5f, kShrinks = 2.0f;
        const auto* const ball = dynamic_cast<const CMovementComponent*>(her.way(game::Way::kMorphBallMovement));
        const Collider* const ground = ball && !ball->in_air ? ball->kept_touch.m_collider.get() : nullptr;
        const float to = ground && ground->m_layers & kRotating ? 1.0f : 0.0f, delta = g_clock->m_delta;
        if (to > m_share) {
            const float next = canonical(m_share + canonical(delta * kGrows));
            return next > to ? to : next;
        }
        if (!(to < m_share)) return m_share;
        const float next = canonical(m_share - canonical(delta * kShrinks));
        return next < to ? to : next;
    }
    constexpr float kFar = 600.0f, kBelow = 350.0f, kLeast = 100.0f, kMost = 550.0f, kPart = 0x1.234568p-9f;   // one in 450
    const Vector3 at = her.place.place(), its = machine.place.place();
    float far = std::fabs(canonical(at.x - its.x));
    if (is_under(far, kFar)) far = canonical(far - std::fabs(canonical(canonical(at.y - its.y) + kBelow)));
    if (far <= kLeast) far = kLeast;
    else if (far >= kMost) far = kMost;
    return canonical(1.0f - canonical(canonical(far - kLeast) * kPart));
}

float CManicMinerBotStunCameraCtrl::hold_back(float share, bool both) {
    constexpr float kFor = 2.0f;
    if (!is_under(m_for, kFor)) return share;
    const float grown = canonical(m_for * 0.5f), most = both ? grown : canonical(1.0f - grown);
    if (both ? most < share : most > share) return most;
    m_for = kFor;
    return share;
}

// It only grows up there, and only shrinks below.
void CManicMinerBotStunCameraCtrl::find_next_share(float above) {
    constexpr float kFrom = 220.0f, kLength = 400.0f, kPart = 0.0025f, kLowest = -370.0f, kLowLength = 500.0f, kLowPart = 0.002f;
    const char* const kCurve = "s";
    if (is_under(kFrom, above)) {
        float over = canonical(above - kFrom);
        if (over <= 0) over = 0;
        else if (over >= kLength) over = kLength;
        const float share = follow_curve(canonical(over * kPart), kCurve);
        if (m_next_share < share) m_next_share = share;
        return;
    }
    if (!(m_next_share > 0)) return;
    if (std::bit_cast<uint32_t>(kLowest) < std::bit_cast<uint32_t>(above)) {
        m_next_share = 0;
        return;
    }
    const float over = canonical(above - kLowest);
    const float share = follow_curve(canonical((over <= 0 ? 0.0f : over >= kLowLength ? kLowLength : over) * kLowPart), kCurve);
    if (!(m_next_share < share)) m_next_share = share;
}

// FIX (A): with no camera to come after it, or once the last of them ends as it is asked, that one is left out; the original reads on through null.
void CManicMinerBotStunCameraCtrl::take_field() {
    constexpr float kDown = 0x1.0a0a3ep+8f, kFar = 0x1.1655c2p+11f, kBesideDown = 0x1.74147ap+7f, kBeside = 0x1.a8fae2p+8f, kBesideFar = 0x1.cf3a3ep+10f, kLeans = 0.11f;
    constexpr float kMiddleUp = 20.0f, kMiddleFar = 1500.0f, kHardly = 0.001f;
    CCameraCtrl::take_field();
    if (!m_part) return;
    const CEntity *const her = game_entities().m_player.get(), *const machine = m_machine.get();
    const auto* const ai = machine ? dynamic_cast<const CManicMinerBotAIComponent*>(machine->way(game::Way::kAI)) : nullptr;
    if (!her || !ai) {
        m_is_over = true;
        return;
    }
    if (!ai->is_stunned() && !action_has(*machine, "Stunned")) m_is_over = true;
    const Vector3 at = her->place.place(), its = machine->place.place();
    const bool both = m_lost_right && m_lost_left;
    const float down = canonical(its.y - (both ? kDown : kBesideDown)), far = canonical(at.z + kBesideFar);
    const Vector3 leans{0, kLeans, -1};
    View middle{{its.x, canonical(its.y - kDown), canonical(at.z + kFar)}, leans}, left{{canonical(its.x - kBeside), down, far}, leans}, right{{canonical(its.x + kBeside), down, far}, leans};

    CCameraCtrl* next = m_part->next();
    for (CCameraCtrl* asked = nullptr; next && next != asked;) {
        asked = next;
        asked->aim(0, true);
        if (asked->is_over()) next = m_part->next();
    }
    if (next) {
        const View its_view{next->m_wanted.position, next->m_wanted.direction};
        if (both) left = right = its_view, middle = {{canonical(its.x + 0.0f), canonical(canonical(its.y + kMiddleUp) + 0.0f), canonical(at.z + kMiddleFar)}, {0, 0, -1}};
        else middle = its_view;
    }

    View wants = right;
    if (both) {
        if (at.x < its.x) wants = left;
    } else if (its.x > at.x) {
        wants = m_lost_right ? middle : left;
    } else if (m_lost_left) {
        wants = middle;
    }

    CameraStand stand{{}, {}, m_part->m_field, m_part->m_roll, wanted_depth()};
    m_share = find_share(*her, *machine, both);
    const float share = hold_back(m_share, both);
    if (crt::gt_or_nan(canonical(share - kHardly), 0) || crt::lt_or_nan(canonical(share + kHardly), 0)) wants = between(wants, middle, follow_curve(share, "s"));
    if (!both) {
        find_next_share(canonical(at.y - its.y));
        if (next && m_next_share > 0) {
            const CameraStand& to = next->m_wanted;
            wants = between(wants, {to.position, to.direction}, m_next_share);
            stand.field = interpolate(stand.field, to.field, m_next_share);
            stand.roll = interpolate(stand.roll, to.roll, m_next_share);
            stand.depth = interpolate(stand.depth, to.depth, m_next_share);
        }
    }
    m_goes_to = wants.at;
    m_looks_to = wants.way;
    m_wanted.field = stand.field, m_wanted.roll = stand.roll, m_wanted.depth = stand.depth;
}

}  // namespace msr::game
