// Where a creature is on its path along the ground, which way it goes there, and what is at both ends of the line that it is on. docs/enemy-movement.md.
#pragma once
#include <cstdint>
#include <optional>

#include "game/world/ground_path.h"

namespace msr::game {

// It keeps its middle a radius away from the ground. So where the ground turns away from it, it goes around the corner on a curve, turning; and where the ground comes toward it,
// it leaves a line, and joins the next one, before the corner itself.
struct GroundWalk {
    static constexpr uint32_t k3dsSize = 0xA5;
    using Line = GroundPath::Line;
    enum class Corner : int32_t { kUnknown = 0, kOuter = 1, kInner = 2, kStraight = 3, kEnd = 4 };   // the last: the path ends there

    // On the line that is nearest to that place. False without one; then only m_at may be new.
    bool find_line(const GroundPath& path, const Vector2& place, float* share);
    void begin_on_line(const GroundPath& path, float share, const Vector2& look);   // both in 0x002BB8B0
    // One that was on a curve as its path was made anew: whether it still is on one, of the new path. In 0x002BB460
    bool stay_on_curve(const GroundPath& path, const Vector2& place, bool upright);

    void look_at_corners(const GroundPath& path);    // at both ends of its line. @ 0x002B8C50
    // Onto the curve of the corner that it goes to, or came from, at that angle of the ground's normal. `upright`: that doesn't turn. @ 0x002B99E8
    void begin_curve(const GroundPath& path, float angle, bool upright);
    void take_angle(bool upright);                   // of the curve: the normal and the way that go with it. @ 0x002BC46C
    // On along the ground by that much of `move` as goes its way, past as many corners as come; `toward` is where it means to look, and what goes against that goes back. Gives the place of its middle.
    // `began_curve`: it came onto a curve, for its movement's `way` (0x002B99E8). `at_end`: the path ended before the move did. `corners`: gone past before. @ 0x002B76DC
    Vector2 go(const GroundPath& path, const Vector2& move, const Vector2& toward, bool upright, bool* began_curve, bool* at_end, uint32_t corners = 0);
    // From its line onto what comes after it, a curve or the next line, or from a curve onto its line. Whether a curve began. @ 0x002B88A0
    bool go_past_corner(const GroundPath& path, bool upright);
    void turn_round(const GroundPath& path);         // @ 0x002B9300
    void turn_toward(const GroundPath& path, const Vector2& way);   // turned round if its line leads away from there. @ 0x002BABA8
    bool goes_onward() const { return m_goes_back ? !m_onward : m_onward; }   // as the path goes. In 0x005A9018

    bool m_onward = true;                            // +0x00, it looks the way that the path goes, right on ground
    Vector2 m_at{0, 0};                              // +0x04, its foot: the nearest place on the path, or on the ground that it came down to
    float m_radius = 0;                              // +0x0C
    Corner m_ahead = Corner::kUnknown;               // +0x10, where it looks
    Corner m_behind = Corner::kUnknown;              // +0x14
    int32_t m_line = -1;                             // +0x18, its number
    bool m_on_curve = false;                         // +0x1C
    float m_angle = -1.0f;                           // +0x20, of the normal, there
    float m_least_angle = 0;                         // +0x24
    float m_most_angle = 0;                          // +0x28
    Line m_now;                                      // +0x2C, its line; on a curve only the corner
    Line m_next;                                     // +0x3C, the line ahead
    Line m_last;                                     // +0x4C, the line behind
    Vector2 m_way{0, 0};                             // +0x5C, that it looks along the ground
    Vector2 m_normal{0, 0};                          // +0x64
    Vector2 m_next_normal{0, 0};                     // +0x6C
    Vector2 m_last_normal{0, 0};                     // +0x74
    Vector2 m_from{0, 0};                            // +0x7C, where its line begins, as it looks
    float m_cut_ahead = 0;                           // +0x84, how far before an inner corner it leaves the line
    float m_cut_behind = 0;                          // +0x88
    bool m_goes_back = false;                        // +0x8C, the other way than it looks
    float m_left = 0;                                // +0x90, of the line, ahead
    float m_gone = 0;                                // +0x94, behind
    std::optional<Vector2> m_next_toward;            // +0x98 and +0xA4, for the next go() in place of where it looks, once
};

}  // namespace msr::game
