#include "game/graphics/attachment.h"

#include "crt/arm_float.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"

namespace msr::game {

using crt::canonical;

namespace {

bool is_nothing(const Matrix& own) {                   // @ 0x005CC8A0, a NaN isn't
    const Matrix none = scale_matrix(1, 1, 1);
    for (int row = 0; row < 4; ++row)
        for (int i = 0; i < 4; ++i)
            if (!(own.rows[row][i] == none.rows[row][i])) return false;
    return true;
}

ObjectPlace of_matrix(const Matrix& at) {
    ObjectPlace place;
    place.m_matrix = at, place.m_known = ObjectPlace::kMatrix;
    return place;
}

bool is_off(float was, float now) {
    constexpr float kLittle = 0.001f;
    return canonical(was - kLittle) > now || canonical(was + kLittle) < now;
}

}  // namespace

Attachment::~Attachment() {
    if (is_free()) return;
    let_go();
    for (Attachment* each = m_first; each;) {
        Attachment* const next = each->m_next;
        each->m_carrier = each->m_previous = each->m_next = nullptr;
        each->m_is_apart = false, each->m_joint = -1;
        each = next;
    }
}

void Attachment::hang_on(Attachment& carrier, int32_t joint, const Matrix& own) {
    if (m_carrier == &carrier) return;
    let_go();
    m_carrier = &carrier;
    m_next = carrier.m_first;
    carrier.m_first = this;
    if (m_next) m_next->m_previous = this;
    m_is_apart = !is_nothing(own);
    if (m_is_apart) m_own = own;
    m_joint = joint;
    if (joint < 0) ++carrier.m_on_whole;
    carrier.carry();
}

void Attachment::let_go() {
    if (!m_carrier) return;
    (m_previous ? m_previous->m_next : m_carrier->m_first) = m_next;
    if (m_next) m_next->m_previous = m_previous;
    follow();
    if (m_joint < 0) --m_carrier->m_on_whole;
    m_carrier = m_previous = m_next = nullptr;
    m_is_apart = false, m_joint = -1;
}

void Attachment::carry() {
    if (m_carries) carry_on();
}

void Attachment::set_carries(bool carries) {
    if (m_carries == carries) return;
    m_carries = carries;
    carry();
}

void Attachment::carry_on() {
    if (m_carrier) {
        if (!follow()) return;
    } else if (m_on_whole > 0 && m_model) {            // in 0x00195464
        m_place = m_model->m_object.m_place;
        m_place.take_scale({1, 1, 1});
    }
    for (Attachment* each = m_first; each; each = each->m_next) each->carry_on();
}

bool Attachment::follow() {
    if (m_model) {                                     // it keeps its own size
        ModelInPass& its = m_model->m_object;
        if (!its.m_on || !its.m_shown) return false;
        find_place(of_matrix(m_carrier->m_place.matrix()));
        its.set_angles(m_place.angles());
        its.set_place(m_place.place());
        return true;
    }
    EffectObject& its = m_effect->m_object;
    if (!its.m_on || !its.m_shown) return false;
    ObjectPlace whole = m_carrier->m_place;            // a model as an effect takes the angles and the size with it, particles only the matrix
    if (!its.is_model()) whole = of_matrix(m_carrier->m_place.matrix());
    find_place(whole);
    const Vector3 scale = its.m_place.scale(), now = m_place.scale();
    if (is_off(scale.x, now.x) || is_off(scale.y, now.y) || is_off(scale.z, now.z)) m_place.take_scale(scale);   // its own: it isn't as large as what it hangs on
    its.take_place(m_place);
    return true;
}

// Without that joint it is on the whole.
void Attachment::find_place(const ObjectPlace& whole) {
    Matrix joint;
    m_place = m_joint >= 0 && m_carrier->m_model && m_carrier->m_model->m_object.m_item->joint_place(m_joint, joint) ? of_matrix(joint) : whole;
    if (m_is_apart) m_place = of_matrix(product(m_place.matrix(), m_own));
}

}  // namespace msr::game
