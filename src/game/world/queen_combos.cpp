#include "game/world/queen_combos.h"

#include <algorithm>
#include <cstring>
#include <string>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/edges.h"
#include "game/reflection/declare.h"

namespace msr::game {

using crt::canonical;

constinit CClass CQueenCombo::s_class = a_class<CQueenCombo, CTypedObject>("CQueenCombo");
constinit CClass CQueenComboAttack::s_class = a_class<CQueenComboAttack, CTypedObject>("CQueenComboAttack");

namespace {

constexpr float kShare = 0x1.0002p-15f;              // of a random number of 15 bits; the greatest is 1

float drawn() { return float(crt::random() & 0x7FFF); }

// FIX (A): null is no names; the original reads through it.
void add_names(const char* names, StringId& text, std::vector<StringId>& to) {
    text = StringId(names);
    for (const char* at = names; at && *at;) {
        const size_t length = std::strcspn(at, ",");
        to.emplace_back(std::string(at, length).c_str());
        at += length;
        if (*at) ++at;
    }
}

bool has(const std::vector<StringId>& names, const StringId& name) { return std::find(names.begin(), names.end(), name) != names.end(); }

// Whether the attack may come now, by itself.
bool may_come(const CQueenComboAttack* which, const List<CAttack*>& may, int32_t power_bombs) {
    return which && which->m_attack && std::find(may.begin(), may.end(), which->m_attack) != may.end() && (!which->m_needs_power_bomb || power_bombs > 0);
}
bool may_come(const CQueenCombo& which, const List<CAttack*>& may, int32_t power_bombs) {
    return which.m_chance > 0 && (!which.m_needs_power_bomb || power_bombs > 0) && may_come(which.m_first, may, power_bombs);
}

// One of them by its chance beside the others'; null when none has one.
template <class T> T* draw(const std::vector<T*>& of, float all) {
    if (!(all > 0)) return nullptr;
    const float to = canonical(canonical(drawn() * kShare) * all);
    float sum = 0;
    for (T* const each : of)
        if ((sum = canonical(each->m_chance + sum)) >= to) return each;
    return nullptr;
}

}  // namespace

void CQueenComboAttack::declare(Declare<CQueenComboAttack>& d) {
    using C = CQueenComboAttack;
    d.field<&C::m_chance>("fProbability", 1.0f);
    d.field<&C::m_seconds>("fTime", 0.0f);
    d.field<&C::m_least_pause>("fNextAttackTimeMin", 0.0f);
    d.field<&C::m_most_pause>("fNextAttackTimeMax", 0.0f);
    d.field<&C::m_abort_when_hit>("bAbortCombo", false);
    d.field<&C::m_needs_power_bomb>("bCheckPowerBomb", false);
    d.property<&C::forbidden, &C::forbid>("m_sForbiddenCombos", "");
}

void CQueenComboAttack::forbid(const char* names) { add_names(names, m_forbidden_text, m_forbidden); }
bool CQueenComboAttack::forbids(const StringId& combo) const { return has(m_forbidden, combo); }

void CQueenCombo::declare(Declare<CQueenCombo>& d) {
    using C = CQueenCombo;
    d.field<&C::m_chance>("fProbability", 1.0f);
    d.field<&C::m_needs_power_bomb>("bCheckPowerBomb", false);
    d.field<&C::m_can_repeat>("bCanRepeat", false);
    d.property<&C::forbidden, &C::forbid>("m_sForbiddenCombos", "");
}

void CQueenCombo::forbid(const char* names) { add_names(names, m_forbidden_text, m_forbidden); }
bool CQueenCombo::forbids(const StringId& combo) const { return has(m_forbidden, combo); }

CQueenCombo* QueenCombos::create(int32_t stage, const char* name) {
    if (stage < 0 || stage >= kStages) return nullptr;
    auto& all = m_of_stage[stage];
    for (const auto& each : all)
        if (std::strcmp(each->m_name.c_str(), name) == 0) return nullptr;
    all.push_back(std::make_unique<CQueenCombo>());
    all.back()->set_defaults();
    all.back()->m_name = StringId(name);
    return all.back().get();
}

CQueenComboAttack* QueenCombos::add(int32_t stage, const char* combo, CAttack* attack, CQueenComboAttack* after) {
    if (stage < 0 || stage >= kStages) return nullptr;
    CQueenComboAttack* const made = m_attacks.emplace_back(std::make_unique<CQueenComboAttack>()).get();
    made->set_defaults();
    made->m_attack = attack;
    for (const auto& each : m_of_stage[stage])
        if (std::strcmp(each->m_name.c_str(), combo) == 0) {
            made->m_combo = each.get();
            break;
        }
    if (!made->m_combo) return made;
    if (after) after->m_next.push_back(made), made->m_after = after;
    else made->m_combo->m_first = made;
    return made;
}

void QueenCombos::clear() {
    for (auto& each : m_of_stage) each.clear();
    m_attacks.clear();
    begin_anew();
}

void QueenCombos::over(CQueenComboAttack* last) {
    m_last = last;
    m_combo = nullptr, m_attack = nullptr;
    m_aborts = m_samus_was_hit = false;
    m_since_hit = 0;
}

void QueenCombos::begin_anew() { over(nullptr), m_count = 0; }

void QueenCombos::draw_combo(const List<CAttack*>& may, int32_t stage, const List<AttackDone>& done, int32_t power_bombs) {
    static const std::vector<std::unique_ptr<CQueenCombo>> kNone;
    over(m_attack ? m_attack : m_last);
    const CQueenCombo* const before = m_last ? m_last->m_combo : nullptr;
    std::vector<CQueenCombo*> could;
    float all = 0;
    for (const auto& each : stage >= 0 && stage < kStages ? m_of_stage[stage] : kNone) {
        if (!may_come(*each, may, power_bombs) || (before == each.get() && !before->m_can_repeat)) continue;
        if (before && (m_last->forbids(each->m_name) || before->forbids(each->m_name))) continue;
        could.push_back(each.get()), all = canonical(each->m_chance + all);
    }
    if (!m_wanted.empty()) {
        const auto wanted = std::find_if(could.rbegin(), could.rend(), [this](const CQueenCombo* each) { return each->m_name == m_wanted; });
        if (wanted != could.rend()) could = std::vector<CQueenCombo*>{*wanted}, all = could[0]->m_chance;
    }
    // Those that begin like one of her last attacks are left out, as long as others are left. But the original looks for each at its own number among those that do so, not among all of them:
    // it finds only as many as stand at the head of the list.
    for (uint32_t ago = 0; ago < done.size(); ++ago) {
        const CClass* const like = (done.end() - 1 - ago)->m_attack->get_class();
        std::vector<CQueenCombo*> alike, others;
        for (CQueenCombo* const each : could)
            if (!std::strstr(each->m_name.c_str(), "Abuse") && each->m_first->m_attack->get_class() == like) alike.push_back(each);
        if (alike.empty()) continue;
        if (alike.size() == could.size()) break;
        for (size_t i = 0; i < could.size(); ++i)
            if (i >= alike.size() || could[i] != alike[i]) others.push_back(could[i]);
        could = others, all = 0;
        for (const CQueenCombo* const each : could) all = canonical(each->m_chance + all);
    }
    if (could.empty() && before && may_come(*before, may, power_bombs)) could.push_back(m_last->m_combo), all = canonical(before->m_chance + all);
    m_combo = draw(could, all);
    if (m_combo) ++m_count;
}

void QueenCombos::draw_next(const List<CAttack*>& may, int32_t power_bombs) {
    std::vector<CQueenComboAttack*> could;
    float all = 0;
    for (CQueenComboAttack* const each : m_attack->m_next)
        if (each->m_chance > 0 && may_come(each, may, power_bombs)) could.push_back(each), all = canonical(each->m_chance + all);
    if (!(all > 0)) return over(m_attack);
    CQueenComboAttack* const next = draw(could, all);
    if (!next) return;
    if (!m_attack->m_abort_when_hit || !next->m_abort_when_hit) m_since_hit = 0, m_samus_was_hit = false;
    m_attack = next;
}

void QueenCombos::choose(List<CAttack*>& may, int32_t stage, const List<AttackDone>& done, int32_t power_bombs, const CAttack& nothing) {
    if (!m_combo) draw_combo(may, stage, done, power_bombs);
    if (!m_combo) return may.clear();
    if (m_attack) draw_next(may, power_bombs);
    else m_attack = m_combo->m_first, m_since_hit = 0, m_samus_was_hit = false;
    may.clear();
    if (!m_attack) return;
    if (m_attack->m_attack == &nothing && plane::whole(m_attack->m_seconds) <= plane::whole(0.01f)) return over(m_attack);
    may.append(m_attack->m_attack);
}

float QueenCombos::pause() const {
    if (!m_attack || !(m_attack->m_least_pause >= 0) || !(m_attack->m_most_pause >= 0)) return 0;
    const float share = canonical(drawn() * kShare), least = m_attack->m_least_pause;
    return canonical(least + canonical(canonical(m_attack->m_most_pause - least) * share));
}

void QueenCombos::attack_ended() {
    if (m_attack && !m_attack->m_next.empty() && !m_aborts) return;
    over(m_attack ? m_attack : m_last);
}

void QueenCombos::let_go(bool given_up) {
    if (given_up) return over(m_last);
    if (m_combo && m_combo->m_name == m_wanted) m_wanted = StringId();
}

void QueenCombos::end(bool forgets_last) { over(forgets_last ? nullptr : m_attack ? m_attack : m_last); }

void QueenCombos::samus_was_hit() {
    m_samus_was_hit = true;
    if (m_attack && m_attack->m_abort_when_hit) m_aborts = true;
}

bool QueenCombos::step(float delta, bool attacks) {
    if (!m_combo || !m_attack || !m_attack->m_abort_when_hit || !m_samus_was_hit) return false;
    m_since_hit = canonical(m_since_hit + delta);
    if (attacks || !m_aborts) return false;
    over(m_attack);
    return true;
}

}  // namespace msr::game
