#include "game/graphics/flat_objects.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace msr::game {

namespace {

void swap_places(PassObject** objects, int32_t a, int32_t b) {
    std::swap(objects[a], objects[b]);
    objects[a]->m_shown_index = a;
    objects[b]->m_shown_index = b;
}

// Both kinds of layer keep their things in the same way.
template <class Objects>
bool add_to(Objects& objects, PassObject& object) {
    if (objects.m_count >= Objects::kRoom) return false;
    object.m_index = int32_t(objects.m_count);
    objects.m_all[objects.m_count++] = &object;
    if (object.m_shown) {
        if (!object.m_on) return true;
        objects.show(object);
    }
    if (object.m_on && object.m_steps) objects.start_steps(object);
    return true;
}

template <class Objects>
bool remove_from(Objects& objects, PassObject& object) {
    const int32_t index = object.m_index;
    if (index < 0 || objects.m_layer != object.m_layer) return false;
    objects.hide(object);
    objects.stop_steps(object);
    object.m_layer = nullptr;
    PassObject* const last = objects.m_all[--objects.m_count];
    objects.m_all[index] = last;
    last->m_index = index;
    object.m_index = -1;
    return true;
}

template <class Objects>
void show_in(Objects& objects, PassObject& object) {
    if (object.m_shown_index != -1 || objects.m_shown_count >= std::size(objects.m_shown)) return;
    object.m_shown_index = int32_t(objects.m_shown_count);
    objects.m_shown[objects.m_shown_count++] = &object;
}

template <class Objects>
void hide_in(Objects& objects, PassObject& object) {
    const int32_t index = object.m_shown_index;
    if (index < 0) return;
    object.m_shown_index = -1;
    if (--objects.m_shown_count != uint32_t(index)) {
        objects.m_shown[index] = objects.m_shown[objects.m_shown_count];
        objects.m_shown[index]->m_shown_index = index;
    }
}

template <class Objects>
void start_steps_in(Objects& objects, PassObject& object) {
    if (object.m_step_index != -1 || objects.m_step_count >= std::size(objects.m_shown)) return;
    object.m_step_index = int32_t(objects.m_step_count);
    objects.m_steps[objects.m_step_count++] = &object;
}

template <class Objects>
void stop_steps_in(Objects& objects, PassObject& object) {
    const int32_t index = object.m_step_index;
    if (index < 0) return;
    object.m_step_index = -1;
    if (--objects.m_step_count != uint32_t(index)) {
        objects.m_steps[index] = objects.m_steps[objects.m_step_count];
        objects.m_steps[index]->m_step_index = index;
    }
}

template <class Objects>
void delete_all_of(Objects& objects) {
    const uint32_t count = objects.m_count;
    for (uint32_t i = 0; i < count; ++i)
        if (PassObject* const object = objects.m_all[i]) {   // @ 0x00198CB4
            object->stop();
            delete object;
        }
}

template <class Objects>
void leave_out_all(Objects& objects, bool out) {
    for (uint32_t i = 0; i < objects.m_count; ++i)
        if (PassObject* const object = objects.m_all[i]) object->m_left_out = out;
}

template <class Objects>
void step_all(Objects& objects, float delta) {
    std::copy_n(objects.m_steps, objects.m_step_count, objects.m_stepping);
    objects.m_stepping_count = objects.m_step_count;
    for (uint32_t i = 0; i < objects.m_stepping_count; ++i) objects.m_stepping[i]->step(delta);
}

}  // namespace

void FlatObjects::step(float delta) {
    step_all(*this, delta);
    if (!m_order_changed) return;
    put_in_order(0, int32_t(m_shown_count) - 1, m_shown);
    m_order_changed = false;
}

bool FlatObjects::add(PassObject& object) { return add_to(*this, object); }
bool FlatObjects::remove(PassObject& object) { return remove_from(*this, object); }

void FlatObjects::show(PassObject& object) {
    if (object.m_shown_index == -1 && m_shown_count < kShownRoom) m_order_changed = true;
    show_in(*this, object);
}

void FlatObjects::hide(PassObject& object) {
    if (object.m_shown_index >= 0) m_order_changed = true;
    hide_in(*this, object);
}

void FlatObjects::start_steps(PassObject& object) { start_steps_in(*this, object); }
void FlatObjects::stop_steps(PassObject& object) { stop_steps_in(*this, object); }
void FlatObjects::delete_all() { delete_all_of(*this); }
void FlatObjects::leave_out(bool out) { leave_out_all(*this, out); }

PassObject* const* FlatObjects::all(uint32_t* count) {
    *count = m_shown_count;
    return m_shown;
}

void WorldObjects::step(float delta) { step_all(*this, delta); }
bool WorldObjects::add(PassObject& object) { return add_to(*this, object); }
bool WorldObjects::remove(PassObject& object) { return remove_from(*this, object); }
void WorldObjects::show(PassObject& object) { show_in(*this, object); }
void WorldObjects::hide(PassObject& object) { hide_in(*this, object); }
void WorldObjects::start_steps(PassObject& object) { start_steps_in(*this, object); }
void WorldObjects::stop_steps(PassObject& object) { stop_steps_in(*this, object); }
void WorldObjects::delete_all() { delete_all_of(*this); }
void WorldObjects::leave_out(bool out) { leave_out_all(*this, out); }

PassObject* const* WorldObjects::all(uint32_t* count) {
    *count = m_shown_count;
    return m_shown;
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
