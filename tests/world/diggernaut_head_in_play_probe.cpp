// The game itself, without a window, with the Diggernaut of Area 7 in its last stage. Its two arms are gone. Stunned, it hangs in the middle, and its round head turns by a sixth at a time and rests. Samus is put on top of it, and then
// the ball without the Spider Ball's button: the head takes both along as it turns, and while it rests they stand still. Further to the side the machine hurts her and throws her off, so both are looked at before that.
#include "diggernaut_ring_in_play.h"

namespace {

// How far round the head one goes, clockwise as it turns; and how far it turns.
struct Ride {
    float from = 0, ring = 0, gone = 0, turned = 0, in_rest = 0;
    uint32_t steps = 0;

    void step(const DiggernautRing& its) {
        const auto& her_moves = dynamic_cast<const CPlayerMovement&>(*her().way(is_ball() ? Way::kMovement : Way::kSamusMovement));
        const Collider* const on = her_moves.kept_touch.m_collider.get();
        if (!on || !(on->m_layers & kRotating) || her_moves.in_air) return void(steps = 0);
        constexpr float kAway = 220 + 41;           // the head's radius, and about that of the ball and of her feet
        const float now = std::asin((here().x - on->m_place.rows[0][3]) / kAway), went = now - std::exchange(from, now), by = its.m_angle - std::exchange(ring, its.m_angle);
        if (steps++ == 0) return;
        gone += went, turned += by;
        if (by == 0) in_rest += std::abs(went);
    }
    bool along() const { return turned > 0.15f && std::abs(gone - turned) < 0.15f * turned && in_rest < 0.015f; }
};

const Part kParts[] = {
    kToItsDoor,
    kItComes,
    {"the fight begins", 120, [](uint32_t) { return machine().ai->m_no_attacks = true, machine().ai->m_fights && fight_camera(); }},
    {"it is stunned", 600, [](uint32_t since) { return goes_down(machine(), since, "stunstage1init", "ring_stunned_1"); }},
    {"an arm", 900, [](uint32_t since) { return loses_arm(since, first_left()); }},
    {"in the second stage", 600, [](uint32_t since) { return goes_down(machine(), since, first_left() ? "stunstage2initright" : "stunstage2initleft", "ring_stunned_2"); }},
    {"the other arm", 900, [](uint32_t since) { return loses_arm(since, !first_left()); }},
    {"on its head", 1500, [](uint32_t since) {
        const Machine it = machine();
        const DiggernautRing& ring = it.ai->m_ring;
        static uint32_t began = 0, ball_from = 0;
        static Ride samus, ball;
        keeps_her_well();
        if (since == 0) stands_at(her(), it.at().x + 700, kGround), hits(it, kMissile, "head", 1e5f);
        press(since < 200 && is_ball() && since % 16 < 8 ? std::vector{kUp} : kNone);
        if (!it.ai->is_stunned() || !ring.m_camera_began || !its_camera()) return false;
        if (!began) began = since;
        const uint32_t now = since - began;
        const Vector3 middle = ring.m_big.m_at;
        if (now == 20) her().put_at({middle.x, middle.y + 350, here().z});
        if (now > 22 && now < 38) samus.step(ring);
        if (now == 22 || now == 38) save("head_samus_" + std::to_string(now));
        if (now > 90 && !ball_from) {
            press(!is_ball() && now % 16 < 8 ? std::vector{kDown} : kNone);
            if (is_ball() && ring.m_rests_for > 0.9f) ball_from = now, her().put_at({middle.x, middle.y + 263, here().z});
        }
        if (!ball_from) return false;
        const uint32_t of_ball = now - ball_from;
        if (of_ball > 3 && of_ball < 75) ball.step(ring);
        if (of_ball == 4 || of_ball == 30 || of_ball == 74) save("head_ball_" + std::to_string(of_ball));
        if (of_ball < 75) return false;
        for (const Ride& each : {samus, ball}) std::printf("  the head turns by %.3f, and takes her along by %.3f; %.4f in its rest\n", double(each.turned), double(each.gone), double(each.in_rest));
        check(samus.along(), "the head takes Samus along as it turns");
        check(ball.along(), "and the ball, which stands still while the head rests");
        return true;
    }},
};
const std::span<const Part> parts = kParts;
const uint32_t kSteps = 7000;
const int kChecks = 14;

}  // namespace
