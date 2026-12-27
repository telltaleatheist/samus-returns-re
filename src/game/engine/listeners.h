// Those who want to hear of something in the game each time it happens, called in the order in which they came. docs/game-object.md, "Who listens".
#pragma once
#include <cstdint>
#include <utility>
#include <vector>

namespace msr::game {

template <class... Given>
class Listeners {
 public:
    // Who keeps it takes it out again before it goes.
    struct Listener {
        void* m_who = nullptr;                               // +0x04
        bool (*m_hears)(void* who, Given... given) = nullptr;   // +0x08, false: it isn't called again
    };

    // While all are called, who comes or goes waits until that is over, and the later of the two holds. Inline in 0x004FB1E8 and 0x004FD694
    void add(const Listener& one) {
        (m_tells ? m_come : m_all).push_back(&one);
        if (m_tells) take_out(m_go, &one);
    }
    void remove(const Listener& one) {
        if (m_tells) m_go.push_back(&one);
        take_out(m_tells ? m_come : m_all, &one);
    }

    // Inline wherever it happens, as in 0x001A9FE0 and 0x003840C4.
    void tell(Given... given) {
        m_tells = true;
        for (uint32_t i = 0; i < m_all.size();) {
            const Listener* const one = m_all[i];
            if (one && one->m_hears && one->m_hears(one->m_who, given...)) ++i;
            else m_all.erase(m_all.begin() + i);
        }
        for (const Listener* const one : m_go) take_out(m_all, one);
        m_go.clear();
        m_all.insert(m_all.end(), m_come.begin(), m_come.end());
        m_come.clear();
        m_tells = false;
    }

 private:
    using List = std::vector<const Listener*>;
    static void take_out(List& from, const Listener* one) {
        for (uint32_t i = 0; i < from.size(); ++i)
            if (from[i] == one) return void(from.erase(from.begin() + i));
    }

    List m_all;             // ours alone: for +0x04
    List m_come;            // ours alone: for +0x1C
    List m_go;              // ours alone: for +0x34
    bool m_tells = false;   // ours alone: for +0x4C
};

}  // namespace msr::game
