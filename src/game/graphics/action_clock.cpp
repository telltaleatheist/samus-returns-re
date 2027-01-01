// How far an action is, what happens in the frames it goes through, and what comes after it. docs/animation-trees.md, "An action's clock".
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/world/actor_actions.h"
#include "game/world/animation_component.h"
#include "game/world/audio_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/player_in_water.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kHair = 0.001f;

int32_t last_frame(const Action& action) { return static_cast<int32_t>(action.frames) - 1; }

// A piece of the time as the action's own speed makes it, in the frame that `at` is in.
float at_its_speed(const ActionCall& speeds, float at, float piece) {
    static const StringId kFactor("Speed Multiplier");
    const int32_t frame = frame_at(at);
    for (const ActionCall::Span& span : speeds.spans)
        if (span.first <= frame && frame <= span.last) {
            float factor = 1.0f;
            if (span.arguments) span.arguments->get_number(kFactor, &factor);
            return canonical(piece * factor);
        }
    return piece;
}

}  // namespace

float frame_near(float seconds) {
    const float frame = canonical(seconds * 30.0f), next = std::ceil(frame);
    return frame - 0.01f <= next && next <= frame + 0.01f ? next : frame;
}

int32_t frame_at(float seconds) { return crt::to_s32(frame_near(seconds)); }

// Going round, it takes off only what it went before the first end, however often it goes round: kept.
// FIX (A): when a whole round leaves no less to go, or rounding takes nothing off any more, it stops. The original never comes back.
float own_seconds(const Action& action, float start, float seconds) {
    static const StringId kSpeed("Anim Speed");
    const auto speeds = std::find_if(action.calls.begin(), action.calls.end(), [](const ActionCall& call) { return call.name == kSpeed; });
    if (speeds == action.calls.end()) return seconds;
    const float greatest = g_clock->m_delta;
    float at = start, to = canonical(start + seconds), piece = 0;
    const auto goes_round = [&] { return to > action.seconds && action.m04 == Action::kRepeats; };
    const auto end = [&] { return to < action.seconds ? to : action.seconds; };
    const auto go = [&](float left) {
        piece = greatest < left ? greatest : left;
        if (!(piece > 0.0f)) return false;
        const float own = at_its_speed(*speeds, at, piece);
        const float was_at = std::exchange(at, canonical(at + own)), had = std::exchange(seconds, canonical(canonical(own - piece) + seconds));
        return at != was_at || seconds != had;
    };
    bool again = goes_round();
    while (at < end() && canonical(at + kHair) < end() && go(canonical(canonical(start + seconds) - at))) {
        to = canonical(start + seconds);
        again |= goes_round();
    }
    for (float before = std::numeric_limits<float>::infinity(); again && seconds < before;) {
        before = seconds;
        const float past = canonical(at - start);
        at = 0.0f;
        to = canonical(seconds - past);
        again = goes_round();
        const float limit = end();   // of the whole round, though the seconds change on the way
        while (at < limit && limit > 0x1.4f8b58p-17f && go(canonical(canonical(seconds - past) - at))) {
            to = canonical(seconds - past);
            again |= goes_round();
        }
    }
    return seconds;
}

void CAnimatedNode::Playing::start(const Action* action, uint32_t flags, int32_t frame) {
    if (m28 == action) m28 = nullptr;
    const float before = m10, length = m28 ? m28->seconds : 0.0f;
    if (m0C) {
        m08 = 1.0f;
        m0C = false;
    }
    const bool keeps_time = flags & (kKeepsPlace | kKeepsSeconds);
    stop(keeps_time);
    if (keeps_time || flags & 0x40 || (flags & 0x80 && m14 < 1))
        if (CAnimationComponent* const its = m30->m_tree->animation()) its->forget_motion();
    m28 = action;
    if (action) {
        float at = 0.0f;
        bool begins = true;
        if (keeps_time) {
            at = flags & kKeepsSeconds ? before : canonical((length > 0.0f ? canonical(action->seconds / length) : 0.0f) * before);
            begins = flags & kMirrors;
            if (begins) at = canonical(action->seconds - at);
        } else {
            at = canonical(static_cast<float>(std::max(frame, 0)) * Action::kFrame);
        }
        set_time(at, false, false, keeps_time);
        if (begins) m18 = m10;
    }
    if (m30->m_runs) begun(!keeps_time);
    const float left = m1C;
    m1C = 0.0f;
    if (flags & kGoesOn && left > 0.0f) forward(left);
}

void CAnimatedNode::Playing::begun(bool tells) {
    if (const Action* const action = m28) {
        if (tells)
            for (const ActionNote& note : action->notes[0]) m30->tell(ActionMoment::kStarted, note.kind, note.arguments.get());
        if (const CEntity* const its = m30->m_tree->m_entity) stop_sounds_of(*its, true, false);   // vtable +0x94. 0x003514F4, 0x002D10BC
    }
    m30->find_mover();
}

void CAnimatedNode::Playing::stop(bool keeps_time) {
    if (!m28 || !m30->m_runs) return;
    if (!keeps_time) {
        for (int32_t frame = frame_at(m10); frame < static_cast<int32_t>(m28->frames); ++frame)
            if (tell_events(frame, true)) return;
        const Action& action = *m28;
        for (const ActionNote& note : action.notes[1]) m30->tell(ActionMoment::kCutShort, note.kind, note.arguments.get());
    }
    if (m28) m30->action_stopped(*m28);
    if (!keeps_time) m20 = m24 = -1;
    m10 = 0.0f;
    m14 = std::min(m28 ? last_frame(*m28) : -1, 0);
    m2C = std::exchange(m28, nullptr);
}

// The player's actions are slowed as the player is, but those that say so only while the chest is under.
float own_seconds(const AnimationTree* tree, const Action& action, float start, float seconds) {
    static const StringId kNotInLow("Ignore Slomo In Low Water");
    const float own = own_seconds(action, start, seconds);
    if (!tree || !tree->m_entity || !g_game || (!g_game->m_chest_is_under && !is_slowed())) return own;
    const int32_t frame = frame_at(start);
    const bool only_deep = std::ranges::any_of(tree->m_animated, [&](const CAnimatedNode* each) {   // @ 0x005E36AC
        return each->m_runs && each->m_playing.m28 && each->m_playing.m28->call(kNotInLow, frame);
    });
    const bool slows = only_deep ? g_game->m_chest_is_under : is_slowed();
    return slows && tree->m_entity == game_entities().m_player.get() ? canonical(g_slowed_time * own) : own;
}

void CAnimatedNode::Playing::forward(float seconds) {
    if (!m28 || (m28->m04 == Action::kStays && m28->seconds == m10)) return;
    if (m04 != 0.0f) {
        if (m04 > 0.0f) {
            m04 = canonical(m04 - seconds);
            if (!(m04 > 0.0f)) m04 = 0.0f;
        }
        return;
    }
    m18 = m10;
    const float end = m28->seconds;
    const bool repeats = m28->m04 == Action::kRepeats;
    float at = canonical(m10 + own_seconds(m30->m_tree, *m28, m10, seconds));
    if (!repeats && canonical(at - kHair) <= end && end <= canonical(at + kHair)) at = end;
    if (at >= end) {
        m1C = at;
        while (at >= end && end > 0.0f) m1C = at = canonical(at - end);
        if (!repeats) m18 = at = end;
    }
    set_time(at, true, true, false);
}

// FIX (A): an action of no length stays at 0. The original never comes back.
void CAnimatedNode::Playing::back(float seconds) {
    if (!m28) return;
    m18 = m10;
    const float end = m28->seconds;
    float at = canonical(m10 - own_seconds(m30->m_tree, *m28, m10, seconds));
    if (at < 0.0f) {
        if (m28->m04 == Action::kRepeats && end > 0.0f) {
            float over = std::fabs(at);
            while (over > end) over = canonical(over - end);
            at = canonical(end - over);
        } else {
            at = 0.0f;
        }
    }
    set_time(at, false, true, false);
}

void CAnimatedNode::Playing::set_time(float seconds, bool since_last, bool with_this, bool keeps_time) {
    const Action* const action = m28;
    if (!action) return;
    m10 = action->seconds < seconds ? action->seconds : seconds;
    const float near = frame_near(m10);
    const int32_t last = last_frame(*action), now = std::min(crt::to_s32(near), last);
    m14 = now;
    m30->set_frame(near);
    bool other = false;   // an event started another action
    if (since_last || with_this) {
        const int32_t from = std::min(since_last ? m24 : now, last), to = std::min(with_this ? now : now - 1, last);
        if (from <= to || action->m04 == Action::kRepeats) {
            const int32_t end = from <= to ? to : last;
            for (int32_t frame = std::max(m24, from); frame <= end && !other; ++frame) other = tell_events(frame, false);
            if (to < from && !other) {   // it went round
                m20 = m24 = -1;
                for (int32_t frame = 0; frame <= to && !other; ++frame) other = tell_events(frame, false);
            }
        }
    } else if (!keeps_time) {
        m20 = 999;
        m24 = now - 1;
    }
    if (other || !m28 || m28->m04 == Action::kRepeats || m28->seconds != m10) return;
    for (const ActionNote& note : m28->notes[2]) m30->tell(ActionMoment::kEnded, note.kind, note.arguments.get());
    m30->action_ended(*action);
}

bool CAnimatedNode::Playing::tell_events(int32_t frame, bool only_sure) {
    if (frame < m24) return false;
    if (m24 != frame) {
        m20 = -1;
        m24 = frame;
    }
    const Action* const action = m28;
    const bool waited = m04 != 0.0f;
    if (static_cast<uint32_t>(frame) >= action->events.size()) return false;
    const std::vector<ActionEvent>& events = action->events[static_cast<size_t>(frame)];
    for (int32_t i = 0; i < static_cast<int32_t>(events.size()); ++i) {
        if (i <= m20) continue;
        m20 = i;
        const ActionEvent& event = events[static_cast<size_t>(i)];
        if (only_sure && event.m10) continue;
        m30->tell(event.m10 ? ActionMoment::kSureEvent : ActionMoment::kEvent, event.kind, event.arguments.get());
        if (m28 != action) return true;
        if (m04 != 0.0f && !waited) {   // it told the action to wait: right here
            m14 = frame;
            m10 = canonical(static_cast<float>(frame) * Action::kFrame);
            return false;
        }
    }
    return false;
}

}  // namespace msr::game
