#include "game/input/prompt.h"

namespace msr::game {

Prompt* g_prompt = nullptr;

void Prompt::step() {
    if (!m_shown || (m_state != kDropped && m_state != kAnswered && m_state != kAnsweredToo))
        return;
    if (m_state == kDropped || m_answered) {
        if (m_state != kDropped)
            m_answered(m_asker, 0);
        m_answered = nullptr;
        m_asker = nullptr;
    }
    m_state = kWaiting;
}

void step_prompt(float) {
    g_prompt->step();
}

}  // namespace msr::game
