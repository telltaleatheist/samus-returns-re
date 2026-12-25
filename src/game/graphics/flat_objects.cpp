#include "game/graphics/flat_objects.h"

#include <algorithm>
#include <utility>

namespace msr::game {

namespace {

void swap_places(PassObject** objects, int32_t a, int32_t b) {
    std::swap(objects[a], objects[b]);
    objects[a]->m_shown_index = a;
    objects[b]->m_shown_index = b;
}

}  // namespace

void FlatObjects::step(float delta) {
    std::copy_n(m_steps, m_step_count, m_stepping);
    m_stepping_count = m_step_count;
    for (uint32_t i = 0; i < m_stepping_count; ++i) m_stepping[i]->step(delta);
    if (!m_order_changed) return;
    put_in_order(0, int32_t(m_shown_count) - 1, m_shown);
    m_order_changed = false;
}

bool FlatObjects::add(PassObject& object) {
    if (m_count >= kRoom) return false;
    object.m_index = int32_t(m_count);
    m_all[m_count++] = &object;
    if (object.m_shown) {
        if (!object.m_on) return true;
        show(object);
    }
    if (object.m_on && object.m_steps) start_steps(object);
    return true;
}

bool FlatObjects::remove(PassObject& object) {
    const int32_t index = object.m_index;
    if (index < 0 || m_layer != object.m_layer) return false;
    hide(object);
    stop_steps(object);
    object.m_layer = nullptr;
    PassObject* const last = m_all[--m_count];
    m_all[index] = last;
    last->m_index = index;
    object.m_index = -1;
    return true;
}

void FlatObjects::show(PassObject& object) {
    if (object.m_shown_index != -1 || m_shown_count >= kShownRoom) return;
    m_order_changed = true;
    object.m_shown_index = int32_t(m_shown_count);
    m_shown[m_shown_count++] = &object;
}

void FlatObjects::hide(PassObject& object) {
    const int32_t index = object.m_shown_index;
    if (index < 0) return;
    object.m_shown_index = -1;
    if (--m_shown_count != uint32_t(index)) {
        m_shown[index] = m_shown[m_shown_count];
        m_shown[index]->m_shown_index = index;
    }
    m_order_changed = true;
}

void FlatObjects::start_steps(PassObject& object) {
    if (object.m_step_index != -1 || m_step_count >= kShownRoom) return;
    object.m_step_index = int32_t(m_step_count);
    m_steps[m_step_count++] = &object;
}

void FlatObjects::stop_steps(PassObject& object) {
    const int32_t index = object.m_step_index;
    if (index < 0) return;
    object.m_step_index = -1;
    if (--m_step_count != uint32_t(index)) {
        m_steps[index] = m_steps[m_step_count];
        m_steps[index]->m_step_index = index;
    }
}

PassObject* const* FlatObjects::all(uint32_t* count) {
    *count = m_shown_count;
    return m_shown;
}

void FlatObjects::delete_all() {
    const uint32_t count = m_count;
    for (uint32_t i = 0; i < count; ++i)
        if (PassObject* const object = m_all[i]) {   // @ 0x00198CB4
            object->stop();
            delete object;
        }
}

void put_in_order(int32_t first, int32_t last, PassObject** objects) {
    while (first < last) {
        const int32_t apart = last - first;
        if (apart < 5) {   // @ 0x0076DB84
            for (int32_t round = 0; round < apart; ++round)
                for (int32_t i = first; i < last - round; ++i)
                    if (objects[i]->m_order < objects[i + 1]->m_order) swap_places(objects, i, i + 1);
            return;
        }
        const int32_t middle = objects[(first + last) / 2]->m_order;
        int32_t up = first, down = last;
        do {
            while (objects[up]->m_order > middle) ++up;
            while (objects[down]->m_order < middle) --down;
            if (up <= down) swap_places(objects, up++, down--);
        } while (up <= down);
        put_in_order(first, down, objects);
        first = up;
    }
}

}  // namespace msr::game
