#include "game/world/animation_component.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/random.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/skeleton.h"
#include "game/math/angles.h"
#include "game/reflection/declare.h"
#include "game/resource/model.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_class.h"
#include "game/world/attack_component.h"
#include "game/world/entity.h"
#include "game/world/model_component.h"
#include "game/world/movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CAnimationComponent::s_class = a_class<CAnimationComponent, CComponent>("CAnimationComponent");

// @ 0x0035184C
void CAnimationComponent::declare(Declare<CAnimationComponent>& d) {
    using C = CAnimationComponent;
    d.field<&C::m_spawn_action>("m_sDefaultSpawnAction", "relax");
    d.told<&C::set_action>("SetAction", "sb");
    d.told<&C::set_default_loop>("SetDefaultLoop", "s");
    d.function<&C::has_track>("HasTrack");
}

CAnimationComponent::CAnimationComponent() = default;
CAnimationComponent::~CAnimationComponent() { delete m_tree; }

CAnimationComponent* animation_of(const CEntity& entity) { return static_cast<CAnimationComponent*>(entity.way(Way::kAnimation)); }

// --- as a part ---------------------------------------------------------------------------------------------------------------

void CAnimationComponent::start() {
    const auto* const group = entity->actor_class ? entity->actor_class->groups.find(StringId("Default")) : nullptr;
    m_actions = group ? group->value : nullptr;
}

void CAnimationComponent::prepare() { m_listener = dynamic_cast<ActionListener*>(entity->way(Way::kCallbacks)); }

void CAnimationComponent::pre_begin_play() {
    if (!m_first.empty()) play(m_first, -1.0f, kOnlyAfter);
    if (!m_first_default.empty()) set_default(m_first_default);
}

// FIX (A): one without a tree only starts nothing. The original reads through null.
void CAnimationComponent::renew() {
    CComponent::renew();
    m_back = false;
    m_place = 0;
    forget_motion();
    mAC = 0;
    if (m_tree) m_tree->start_again();
    if (!m_first_default.empty() && !(m_default == m_first_default)) m_default = m_first_default, mB4 = 0;
    play(m_first.empty() ? m_default : m_first, -1.0f, kOnlyAfter);
}

// FIX (A): one without a tree does nothing. The original reads through null.
void CAnimationComponent::step(float delta) {
    if (mB4 > 0.0f) {
        mB4 = canonical(mB4 - delta);
        if (mB4 < 0.0f) {
            mB4 = 0.0f;
            m_default = std::strstr(m_later.c_str(), "relax") ? m_later : StringId("relax");
        }
    }
    if (m_tree) m_tree->step(delta, m_back);
}

void CAnimationComponent::turned(const Vector3&) {
    mAC = 0;
    forget_motion();
}

bool CAnimationComponent::use_tree(const StringId& path) {
    if (!m_tree && g_animation_tree_files && (m_tree = g_animation_tree_files->make(path).release())) m_tree->belong_to(*entity);
    return m_tree;
}

void CAnimationComponent::stop_all() {
    if (!m_tree) return;
    for (CAnimatedNode* const node : m_tree->m_animated) node->m_playing.stop(false);
}

int32_t CAnimationComponent::call(FunctionCall& given) {
    static const StringId kFirst("SetInitialAction"), kFirstDefault("SetInitialDefaultLoop"), kTree("LoadAnimTree"), kDefault("GetDefaultLoop"),
        kAnimation("Anim");
    char text[MemoryStream::kText + 1] = {};
    const auto name = [&] {
        given.arguments.read_text(text);
        return StringId(text);
    };
    if (given.function == kFirst) {
        m_first = name();
    } else if (given.function == kFirstDefault) {
        m_first_default = name();
    } else if (given.function == kTree) {
        use_tree(name());
    } else if (!given.m30 && given.function == kDefault) {
        given.arguments.write(m_default.c_str(), static_cast<uint32_t>(std::strlen(m_default.c_str())) + 1);
    } else if (!given.m30 && given.function == kAnimation) {
        return 0;
    } else {
        return CComponent::call(given);
    }
    return 1;
}

void CAnimationComponent::set_action(MemoryStream& given) {
    char name[MemoryStream::kText + 1] = {};
    uint8_t only_after = 0;
    given.read_text(name);
    given.read(&only_after, 1);
    play(StringId(name), -1.0f, only_after ? kOnlyAfter : 0);
}

void CAnimationComponent::set_default_loop(MemoryStream& given) {
    char name[MemoryStream::kText + 1] = {};
    given.read_text(name);
    set_default(StringId(name));
}

void CAnimationComponent::happened(int16_t kind, NamedValues& arguments) {
    static const StringId kRaw("Raw");               // all its parts know of it at once
    if (kind == 20) return plays_another(arguments);
    if (kind != 147 && kind != 66) return;
    const auto* const moves = static_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    if (kind == 66 && !moves) return;
    bool raw = false;
    arguments.get(kRaw.hash(), &raw);
    const Vector3 is = entity->place.angles();
    const Vector3 other = kind == 147 ? Vector3{-is.x, -is.y, -is.z} : within_half_turn({0, crt::f32_atan2(moves->look.x, moves->look.z), 0});   // 66: the way it looks
    if (raw) return entity->face(other);
    entity->place.take_angles(other);
    entity->was_turned = true;
}

void CAnimationComponent::plays_another(NamedValues& arguments) {
    static const StringId kAction("Action"), kForce("Force"), kIsAttack("Is Attack"), kFrame("Frame"), kProbability("Probability");
    String action;
    bool forced = false, is_attack = false;
    int32_t frame = 0;
    float chance = 1;
    arguments.get(kAction.hash(), &action);
    arguments.get(kForce.hash(), &forced);
    arguments.get(kIsAttack.hash(), &is_attack);
    arguments.get(kFrame.hash(), &frame);
    arguments.get_number(kProbability, &chance);
    if (!*action.c_str() || (chance < 1 && canonical(float(crt::random() & 0x7FFF) * 0x1.0002p-15f) > chance)) return;
    if (auto* const attack = is_attack ? dynamic_cast<CAttackComponent*>(entity->way(Way::kAttack)) : nullptr) attack->start_attack(-1.0f, StringId(action.c_str()), forced, false, frame);
    else start_action(*entity, action.c_str(), forced, frame);
}

bool CAnimationComponent::has_track(const char* name) { return action_has(*entity, name); }

// --- what plays --------------------------------------------------------------------------------------------------------------

bool CAnimationComponent::play(const StringId& name, float seconds, uint32_t flags, int32_t frame, const CAnimatedNode* from) {
    const AnimationTree::Named* const whole = m_tree ? m_tree->named(StringId("FullBody")) : nullptr;
    if (!whole || !m_tree->play(*whole, name, seconds, flags, frame, from)) return false;
    auto* const model = flags & kUpdatesModel ? dynamic_cast<CModelUpdaterComponent*>(entity->way(Way::kModelUpdater)) : nullptr;
    if (model && model->m_held) model->m_held->step_at_once(0, true);
    return true;
}

void CAnimationComponent::play_named(const StringId& name, float seconds, bool keeps_seconds, int32_t frame, bool only_after) {
    if (!name.empty()) play(name, seconds, (only_after ? kOnlyAfter : 0u) | (keeps_seconds ? kKeepsSeconds : 0u), frame);
}

bool CAnimationComponent::may_play(const StringId& name, uint32_t flags) const {
    ActionRequest request{.name = name, .flags = flags};
    if (m_tree)
        for (const CAnimatedNode* const node : m_tree->m_animated)
            if (node->m_runs && node->may_play(request)) return true;
    return false;
}

void CAnimationComponent::set_default(const StringId& name) {
    if (m_default == name) return;
    m_default = name;
    mB4 = 0.0f;
}

void CAnimationComponent::set_time(float seconds, bool tells_events) {
    if (!m_tree) return;
    for (CAnimatedNode* const node : m_tree->m_animated)
        if (node->m_runs) node->m_playing.set_time(seconds, tells_events, true, false);
}

void CAnimationComponent::set_time_in(const char* nodes, float seconds, bool since_last) {
    const AnimationTree::Named* const named = m_tree ? m_tree->named(StringId(nodes)) : nullptr;
    if (!named) return;
    for (CAnimatedNode* const node : named->nodes) node->m_playing.set_time(seconds, since_last, true, false);
}

static const CAnimatedNode* first_of(const AnimationTree* tree, const char* nodes) {
    const AnimationTree::Named* const named = tree ? tree->named(StringId(nodes)) : nullptr;
    return named && !named->nodes.empty() ? named->nodes[0] : nullptr;
}

const Action* CAnimationComponent::action_in(const char* nodes) const {
    const CAnimatedNode* const first = first_of(m_tree, nodes);
    return first ? first->m_playing.m28 : nullptr;
}

const Action* CAnimationComponent::action_before(const char* nodes) const {
    const CAnimatedNode* const first = first_of(m_tree, nodes);
    return first ? first->m_playing.m2C : nullptr;
}

float CAnimationComponent::seconds_in(const char* nodes) const {
    const CAnimatedNode* const first = first_of(m_tree, nodes);
    return first ? first->m_playing.m10 : 0.0f;
}

int32_t CAnimationComponent::frame_in(const char* nodes) const {
    const CAnimatedNode* const first = first_of(m_tree, nodes);
    return first ? first->m_playing.m14 : 0;
}

void CAnimationComponent::hold(bool holds) {
    if (!m_tree) return;
    for (CAnimatedNode* const node : m_tree->m_animated) node->m_playing.m04 = holds ? -1.0f : 0.0f;
}

bool CAnimationComponent::is_over() const {
    if (!m_tree) return true;
    for (const CAnimatedNode* const node : m_tree->m_animated) {
        if (!node->m_runs) continue;
        const Action* const action = node->m_playing.m28;
        if (!action || action->m04 == Action::kRepeats || action->seconds != node->m_playing.m10) return false;
    }
    return true;
}

StringId CAnimationComponent::asked_for() const {
    if (m_tree)
        for (const CAnimatedNode* const node : m_tree->m_animated)
            if (node->m_runs) return node->m94;
    return StringId();
}

// Who joins or leaves while they are being told does so afterwards.
void CAnimationComponent::listen(ActionEndListener& who) {
    std::erase(m_is_telling ? m_leaves : m_ends_told, &who);
    (m_is_telling ? m_joins : m_ends_told).push_back(&who);
}

void CAnimationComponent::stop_listening(ActionEndListener& who) {
    std::erase(m_is_telling ? m_joins : m_ends_told, &who);
    if (m_is_telling) m_leaves.push_back(&who);
}

// With 0x00353330. One of those that are told may have begun another action.
void CAnimationComponent::go_on(const Action& ended, const CAnimatedNode& node) {
    m_is_telling = true;
    for (size_t i = 0; i < m_ends_told.size();)
        if (m_ends_told[i]->action_ended(ended)) ++i;
        else m_ends_told.erase(m_ends_told.begin() + static_cast<ptrdiff_t>(i));
    for (ActionEndListener* const who : std::exchange(m_leaves, {})) std::erase(m_ends_told, who);
    for (ActionEndListener* const who : std::exchange(m_joins, {})) m_ends_told.push_back(who);
    m_is_telling = false;
    if (node.m_playing.m28 != &ended || ended.m04 == Action::kStays) return;
    const bool names_none = ended.m24.empty();
    play(names_none ? m_default : ended.m24, ended.m18, names_none ? kOnlyAfter : kOnlyAfter | kGoesOn, 0, &node);
}

bool CAnimationComponent::steps_joints_at_once() const { return any_has(Action::kStepsJoints); }
bool CAnimationComponent::steps_hidden() const { return any_has(Action::kStepsHidden); }

bool CAnimationComponent::any_has(uint32_t flag) const {
    if (m_tree)
        for (const CAnimatedNode* const node : m_tree->m_animated)
            if (node->m_playing.m28 && node->m_playing.m28->flags & flag) return true;
    return false;
}

const Action* CAnimationComponent::find_action(const StringId& half, const StringId& name, bool by_place) const {
    const auto* const set = m_actions ? m_actions->sets.find(half) : nullptr;
    return set && set->value ? set->value->find(name, by_place ? m_place : 0) : nullptr;
}

const Action* CAnimationComponent::find_moving(const StringId& name) const {
    if (name.empty() || !m_actions) return nullptr;
    for (const auto* set = m_actions->sets.first(); set; set = set->next)
        if (const Action* const one = find_action(set->key, name, false); one && one->flags & Action::kMovesIt) return one;
    return nullptr;
}

NamedValues* CAnimationComponent::tag(const StringId& name) const {
    const ActionCall::Span* const span = m_tree ? m_tree->tag(name) : nullptr;
    return span ? span->arguments.get() : nullptr;
}

bool CAnimationComponent::tag_number(const StringId& of, const StringId& argument, float* value) const {
    NamedValues* const arguments = tag(of);
    return arguments && arguments->get_number(argument, value);
}

// --- how it moves the creature -----------------------------------------------------------------------------------------------

namespace {

constexpr int32_t kHardly = 0x34000000;   // the bits of 1.2e-7

const resource::AnimatedJoint* mover_in(const KeptAnimation* animation) {
    static const uint32_t kJoint = name_hash("DC_RootMotion");
    return animation && animation->m_animation.m_object ? animation->m_animation.m_object->find(kJoint) : nullptr;
}

// The frame at that time, to a hundredth.
float hundredths(const KeptAnimation& animation, float seconds) {
    return canonical(std::floor(canonical(canonical(animation.m_animation.m_speed * seconds) * 100.0f)) * 0.01f);
}

}  // namespace

bool CAnimationComponent::joint_in(float seconds, const Action* action, const StringId& joint, Matrix* out, bool with_models) const {
    static const StringId kDefault("Default");
    if (!action) return false;
    if (seconds < 0) seconds = canonical(static_cast<float>(static_cast<int32_t>(action->frames)) * 30.0f);
    CComponent* const model = entity->way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    const KeptAnimation* const animation = action->animation(kDefault);
    if (!drawn || !drawn->model() || !animation || !animation->m_animation.m_object) return false;   // FIX (A): the original reads through null
    const Joint* its = drawn->model()->m_skeleton->find(joint.hash());
    if (!its) return false;
    const float frame = hundredths(*animation, seconds);
    *out = scale_matrix(1, 1, 1);
    for (; its; its = its->m_parent) {
        const resource::AnimatedJoint* const moves = animation->m_animation.m_object->find(its->m_name.hash());
        *out = product(moves ? joint_at(*moves, frame) : *its->m_place, *out);
    }
    if (with_models) *out = product(drawn->model()->m40, *out);
    return true;
}

// FIX (A): an action without that animation doesn't move it. The original reads through null.
Matrix CAnimationComponent::motion(float at, float seconds, const Action* action, bool own_speed, bool tweaked, uint32_t parts) const {
    static const StringId kDefault("Default"), kFactor("Factor"), kDisplacement("Tweak Displacement"), kDelta("Tweak Compute Delta"),
        kAxes[3] = {StringId("Multiplier X"), StringId("Multiplier Y"), StringId("Multiplier Z")};
    const Matrix none = scale_matrix(1, 1, 1);
    if (!action || m_back || !parts) return none;
    const KeptAnimation* const animation = action->animation(kDefault);
    const resource::AnimatedJoint* const joint = mover_in(animation);
    if (!joint) return none;
    const float end = action->seconds;
    const bool repeats = action->m04 == Action::kRepeats;
    float to = canonical(at + (own_speed ? own_seconds(m_tree, *action, at, seconds) : seconds));
    if (!repeats && canonical(to - 0.001f) <= end && end <= canonical(to + 0.001f)) to = end;
    const auto moved = [&](const resource::AnimatedJoint& by, float from, float until) {
        return joint_moves(by, from, until, parts & kMotionPlace, parts & kMotionTurn);
    };
    const float first = hundredths(*animation, at), last = hundredths(*animation, to > end ? end : to);
    Matrix out = canonical(first + 0x1p-23f) < last ? moved(*joint, first, last) : none;
    if (to > end) {
        const Action* next = repeats ? action : nullptr;
        if (!repeats && !action->m24.empty() && m_actions)
            for (const auto* set = m_actions->sets.first(); set && !next; set = set->next) {
                const Action* const one = set->value->find(action->m24, 0);
                if (one && (!(parts & kMotionPlace) || one->flags & Action::kMovesIt) && (!(parts & kMotionTurn) || one->flags & Action::kTurnsIt)) next = one;
            }
        const KeptAnimation* const after = next ? next->animation(kDefault) : nullptr;
        if (const resource::AnimatedJoint* const its = mover_in(after)) {
            const float over = canonical(to - end), whole = after->m_animation.m_seconds;
            const float until = hundredths(*after, whole > over ? over : whole);
            if (std::bit_cast<int32_t>(until) > kHardly) out = product(out, moved(*its, 0.0f, until));
        }
    }
    if (!(parts & kMotionPlace)) {
        out.rows[0][3] = out.rows[1][3] = out.rows[2][3] = 0.0f;
        return out;
    }
    if (!tweaked) return out;
    const int32_t frame = frame_at(at);
    float factor = 1.0f, by[3] = {1.0f, 1.0f, 1.0f};
    NamedValues* const all = action->arguments(kDisplacement, frame);
    const bool has_factor = all && all->get_number(kFactor, &factor);
    NamedValues* const each = action->arguments(kDelta, frame);
    if (!has_factor && !each) return out;
    for (int i = 0; i < 3; ++i) {
        if (each) each->get_number(kAxes[i], &by[i]);
        out.rows[i][3] = canonical(out.rows[i][3] * canonical(by[i] * factor));
    }
    return out;
}

Matrix CAnimationComponent::motion_ahead(float seconds, bool own_speed, bool tweaked, uint32_t parts) const {
    const CAnimatedNode* const mover = m_tree ? m_tree->m144 : nullptr;
    const Action* const action = mover ? mover->m_playing.m28 : nullptr;
    if (!action) return scale_matrix(1, 1, 1);
    const AnimationTree::Named* const half = m_tree->named(action->set->name);
    return motion(half ? half->nodes[0]->m_playing.m10 : 0.0f, seconds, action, own_speed, tweaked, parts);
}

Matrix CAnimationComponent::motion_from(float at, float seconds, bool own_speed, bool tweaked, uint32_t parts) const {
    const CAnimatedNode* const mover = m_tree ? m_tree->m144 : nullptr;
    const Action* const action = mover ? mover->m_playing.m28 : nullptr;
    return action ? motion(at, seconds, action, own_speed, tweaked, parts) : scale_matrix(1, 1, 1);
}

Matrix CAnimationComponent::motion_so_far(uint32_t parts) const {
    const CAnimatedNode* const mover = m_tree ? m_tree->m144 : nullptr;
    const Action* const action = mover ? mover->m_playing.m28 : nullptr;
    if (!action) return scale_matrix(1, 1, 1);
    const AnimationTree::Named* const half = m_tree->named(action->set->name);
    return motion(0, half ? half->nodes[0]->m_playing.m10 : 0.0f, action, false, true, parts);
}

Matrix CAnimationComponent::motion_left(uint32_t parts) const {
    const CAnimatedNode* const mover = m_tree ? m_tree->m144 : nullptr;
    const Action* const action = mover ? mover->m_playing.m28 : nullptr;
    if (!action) return scale_matrix(1, 1, 1);
    const AnimationTree::Named* const half = m_tree->named(action->set->name);
    const float at = half ? half->nodes[0]->m_playing.m10 : 0.0f;
    return motion(at, canonical(action->seconds - at), action, false, true, parts);
}

const Action* CAnimationComponent::find_for_joint(const StringId& name, const StringId& joint) const {
    const Action* action = nullptr;
    if (m_tree && m_actions)
        for (const auto* set = m_actions->sets.first(); set; set = set->next) {
            const auto* const node = dynamic_cast<const CAnimatedNode*>(m_tree->node(set->key));
            if (!node) continue;
            action = find_action(set->key, name, false);
            if (!action || !node->m_animation) continue;
            const std::vector<uint32_t>& only = node->m_animation->m_only;
            if (only.empty() || std::find(only.begin(), only.end(), joint.hash()) != only.end()) break;
        }
    return action;
}

bool CAnimationComponent::motion_of(const StringId& name, Matrix* out) const {
    static const StringId kJoint("DC_RootMotion");
    const Action* const action = find_for_joint(name, kJoint);
    Matrix first = scale_matrix(1, 1, 1), last = first;
    if (!action || !joint_in(0, action, kJoint, &first, false) || !joint_in(action->seconds, action, kJoint, &last, false)) return false;
    *out = product(inverse(first), last);            // FIX (A): without an inverse the original goes on with what its stack held
    return true;
}

Vector3 CAnimationComponent::way_of(const Action& action, const Vector3& angles) const {
    const Matrix moves = motion(0, action.seconds, &action, true, true, kMotionPlace);
    return msr::turned(turn_by(angles), {moves.rows[0][3], moves.rows[1][3], moves.rows[2][3]});
}

Vector3 CAnimationComponent::whole_way(const Vector3& angles) const {
    const CAnimatedNode* const mover = m_tree ? m_tree->m144 : nullptr;
    const Action* const action = mover ? mover->m_playing.m28 : nullptr;
    if (!action) return {0, 0, 0};
    const Matrix moves = motion(0, action->seconds, action, false, false, kMotionPlace);
    return msr::turned(turn_by(angles), {moves.rows[0][3], moves.rows[1][3], moves.rows[2][3]});
}

void CAnimationComponent::keep_motion(const Action& stopped) {
    const float left = canonical(stopped.seconds - mAC);
    if (stopped.m04 == Action::kRepeats || std::bit_cast<int32_t>(left) <= kHardly || !mA4) return;
    uint32_t parts = 0;
    if (mA4 & kMotionPlace && stopped.flags & Action::kMovesIt) parts |= kMotionPlace;
    if (mA4 & kMotionTurn && stopped.flags & Action::kTurnsIt) parts |= kMotionTurn;
    m_motion = motion(mAC, left, &stopped, false, true, parts);
    mA0 |= 4;
    mA8 = parts;
}

void CAnimationComponent::forget_motion() {
    m_motion = scale_matrix(1, 1, 1);
    m88 = m94 = {0, 0, 0};
    mA0 = 7;
    mA8 = 0;
}

}  // namespace msr::game
