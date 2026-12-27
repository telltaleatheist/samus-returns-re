// The states that a part of an entity goes through: one at a time, each with a number, by which the part asks for the next. docs/smart-objects.md
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace msr::game {

// kNone is the number that stands for no state; those that can be asked for are below it. The original has one of these for each part that uses it, all alike: the usable part's has the vtable 0x006CD054.
template <class Owner, uint32_t kNone>
class NumberedStates {
 public:
    static constexpr uint32_t k3dsSize = 0x3C;
    struct State {
        uint32_t number;                             // +0x08
        void (Owner::*begins)();                     // +0x0C; the original says which came before: before()
        void (Owner::*ends)();                       // +0x14; and here which comes: soon()
        void (Owner::*steps)(float delta);           // +0x1C
    };
    NumberedStates() = default;
    NumberedStates(const NumberedStates&) = delete;

    // Of two with one number it keeps the first. @ 0x006A676C
    void add(const State& state) {
        if (!find(state.number)) m_all.push_back(state);
    }
    uint32_t now() const { return m_now; }
    uint32_t before() const { return m_before; }     // the one that it came from; kNone: none
    uint32_t soon() const { return m_asked < kNone ? m_asked : m_now; }   // the one that is asked for and hasn't begun, or else the one now

    // From now on, or once the step it is in is over. @ 0x006A67CC, and inline
    void ask(Owner& owner, uint32_t number) {
        m_asked = number;
        if (!m_steps) change(owner);
    }

    // One that is asked for meanwhile steps too, up to ten in one step. @ 0x006A65F8
    void step(Owner& owner, float delta) {
        m_steps = true;
        for (int times = 0; times < 10 && m_now != kNone; ++times) {
            if (const State* const state = find(m_now); state->steps) (owner.*state->steps)(delta);
            if (m_asked == kNone) break;
            change(owner);
        }
        m_steps = false;
    }

 private:
    const State* find(uint32_t number) const {
        const auto found = std::ranges::find(m_all, number, &State::number);
        return found == m_all.end() ? nullptr : &*found;
    }

    // @ 0x006A6504
    void change(Owner& owner) {
        if (m_asked >= kNone) return;
        if (const State* const next = find(m_asked); next && m_now != m_asked) {
            if (const State* const before = find(m_now); before && before->ends) (owner.*before->ends)();
            m_before = m_now;
            m_now = next->number;
            if (next->begins) (owner.*next->begins)();
        }
        m_asked = kNone;
    }

    uint32_t m_now = kNone;                          // +0x08, a pointer to it in the original
    uint32_t m_before = kNone;                       // +0x0C, the same
    std::vector<State> m_all;                        // +0x10, room for eight in the original
    uint32_t m_asked = kNone;                        // +0x34
    bool m_steps = false;                            // +0x38
    // +0x39 not kept, 1 byte: it changes only at a step; nothing found sets it
};

}  // namespace msr::game
