#include "game/graphics/animation_nodes.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <string_view>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/graphics/animation.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/world/actor_actions.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/gun_component.h"

namespace msr::game {

using crt::canonical;

namespace {

// What a text stands for, 0 for one that isn't there. "ALL" is 0xFFFF everywhere.
template <size_t N>
uint16_t number_of(const char* text, const std::string_view (&names)[N]) {
    if (std::string_view(text) == "ALL") return 0xFFFF;
    const auto* const at = std::find(names, names + N, text);
    return at == names + N ? 0 : static_cast<uint16_t>(at - names + 1);
}
constexpr std::string_view kSpaces[] = {"WORLD", "LOCAL", "MODEL"};   // in 0x0025D134
constexpr std::string_view kAxes[] = {"X", "Y", "Z", "NEG_X", "NEG_Y", "NEG_Z"};   // in 0x003160C0

// Something that lasts so long, give or take 0.001.
bool lasts(float seconds) { return canonical(seconds - 0.001f) > 0.0f || canonical(seconds + 0.001f) < 0.0f; }

}  // namespace

constinit CClass CAnimTreeElement::s_class = a_class<CAnimTreeElement, CTypedObject>("CAnimTreeElement");
constinit CClass CAnimTreeNode::s_class = a_class<CAnimTreeNode, CAnimTreeElement>("CAnimTreeNode");
constinit CClass CAnimatedNode::s_class = a_class<CAnimatedNode, CAnimTreeNode>("CAnimatedNode");
constinit CClass CSkeletalAnimationNode::s_class = a_class<CSkeletalAnimationNode, CAnimatedNode>("CSkeletalAnimationNode");
constinit CClass CSimpleSkeletalAnimationNode::s_class = a_class<CSimpleSkeletalAnimationNode, CAnimatedNode>("CSimpleSkeletalAnimationNode");
constinit CClass CSkeletalMultiAnimation::s_class = a_class<CSkeletalMultiAnimation, CSkeletalAnimationNode>("CSkeletalMultiAnimation");
constinit CClass CSamusBaseAnimationNode::s_class = a_class<CSamusBaseAnimationNode, CSkeletalMultiAnimation>("CSamusBaseAnimationNode");
constinit CClass CNodeFilterNode::s_class = a_class<CNodeFilterNode, CAnimTreeNode>("CNodeFilterNode");
constinit CClass CAnimTreeControl::s_class = a_class<CAnimTreeControl, CAnimTreeElement>("CAnimTreeControl");
constinit CClass CBoneControl::s_class = a_class<CBoneControl, CAnimTreeControl>("CBoneControl");
constinit CClass CLookAtPosControl::s_class = a_class<CLookAtPosControl, CBoneControl>("CLookAtPosControl");

// None has a field or a function by name.
void CAnimTreeElement::declare(Declare<CAnimTreeElement>&) {}   // @ 0x002E42A0
void CAnimTreeNode::declare(Declare<CAnimTreeNode>&) {}   // @ 0x002A2A48
void CAnimatedNode::declare(Declare<CAnimatedNode>&) {}   // @ 0x002A371C
void CSkeletalAnimationNode::declare(Declare<CSkeletalAnimationNode>&) {}   // @ 0x003B0A58
void CSimpleSkeletalAnimationNode::declare(Declare<CSimpleSkeletalAnimationNode>&) {}   // @ 0x0041B268
void CSkeletalMultiAnimation::declare(Declare<CSkeletalMultiAnimation>&) {}   // @ 0x003BBF78
void CSamusBaseAnimationNode::declare(Declare<CSamusBaseAnimationNode>&) {}   // @ 0x003BAA70
void CNodeFilterNode::declare(Declare<CNodeFilterNode>&) {}   // @ 0x002DCD10
void CAnimTreeControl::declare(Declare<CAnimTreeControl>&) {}   // @ 0x002E40D4
void CBoneControl::declare(Declare<CBoneControl>&) {}   // @ 0x0025D494
void CLookAtPosControl::declare(Declare<CLookAtPosControl>&) {}   // @ 0x00316800

void CAnimTreeElement::begin(const AnimationTreeFile::Part& part, AnimationTree& tree) {
    m_part = &part;
    m_tree = &tree;
    make();
}

void CAnimTreeElement::take_arguments() {
    if (!m_part) return;
    MemoryStream values;
    values.write(m_part->arguments.values);
    for (const TreeArguments::Entry& entry : m_part->arguments.entries) {
        values.move_to(entry.place);
        if (entry.kind == 'b') {
            uint8_t flag = 0;
            values.read(&flag, 1);
            set_flag(entry.name, flag != 0);
        } else if (entry.kind == 'f') {
            float number = 0;
            values.read(&number, 4);
            set_number(entry.name, number);
        } else if (entry.kind == 'i') {
            int32_t count = 0;
            values.read(&count, 4);
            set_count(entry.name, count);
        } else if (entry.kind == 's') {
            char text[MemoryStream::kText + 1];
            values.read_text(text);
            set_text(entry.name, text);
        }
    }
}

void CAnimTreeNode::hang(CAnimTreeNode& node) {
    node.m_parent = this;
    m_nodes.push_back(&node);
    m_shares.push_back(0.0f);
}

void CAnimTreeNode::configure() {
    take_arguments();
    share_at_first();
    for (CAnimTreeNode* const node : m_nodes) node->configure();
}

void CAnimTreeNode::reset() {
    clear();
    share_at_first();
    for (CAnimTreeNode* const node : m_nodes) node->reset();
}

void CAnimTreeNode::clear() {
    m_runs = false;
    m_share = 0.0f;
}

// FIX (A): a node without others has no share to give. The original writes past an empty list.
void CAnimTreeNode::share_at_first() {
    if (!m_shares.empty()) set_share(1.0f, 0);
}

void CNodeFilterNode::share_at_first() {
    for (uint32_t i = 0; i < std::min<size_t>(m_shares.size(), 2); ++i) set_share(1.0f, i);
}

void CAnimTreeNode::give_share(uint32_t to) {
    CAnimTreeNode& node = *m_nodes[to];
    node.m_share = canonical(m_share * m_shares[to]);
    if (!node.m_runs && node.m_share > 0.0f) {
        node.m_runs = true;
        node.started();
    } else if (node.m_runs && node.m_share == 0.0f) {
        node.m_runs = false;
        node.stopped();
    }
}

void CAnimTreeNode::share_out() {
    for (uint32_t i = 0; i < m_nodes.size(); ++i) {
        give_share(i);
        m_nodes[i]->share_out();
    }
}

void CAnimTreeNode::step(float seconds) {
    if (m_runs) run(seconds);
    for (uint32_t i = 0; i < m_nodes.size(); ++i) {
        give_share(i);
        m_nodes[i]->step(seconds);
    }
}

// FIX (A): the original reads through null for one without a part.
void CAnimTreeNode::run(float seconds) {
    if (AnimationPart* const part = pose_part()) part->step(seconds);
}

void CAnimatedNode::begin(const AnimationTreeFile::Part& part, AnimationTree& tree) {
    CAnimTreeNode::begin(part, tree);
    m_playing.m34 = ObjectRef(this);
    m_playing.m30 = this;
}

AnimationPart* CAnimatedNode::pose_part() { return m_animation; }
AnimationPart* CNodeFilterNode::pose_part() { return m_halves; }

// FIX (A), in these three: a node of this class itself has no animation, from which the original reads through null.
void CAnimatedNode::set_text(const StringId& name, const char* to) {
    if (!m_animation) return;
    if (name == StringId("Bone")) m_animation->only(StringId(to).hash());
    if (name == StringId("BoneHierarchy")) m_animation->only_from(StringId(to).hash());
}

void CAnimatedNode::set_flag(const StringId& name, bool to) {
    if (name == StringId("Events")) m55 = to;
    if (name == StringId("RootMotion")) m56 = to;
}

void CAnimatedNode::set_number(const StringId& name, float to) {
    if (name == StringId("EventsWeightThreshold")) m50 = to;
}

void CAnimatedNode::clear() {
    CAnimTreeNode::clear();
    m_playing = Playing{.m30 = m_playing.m30, .m34 = m_playing.m34};
    m57 = m58 = false;
}

void CAnimatedNode::started() { m_playing.begun(true); }
void CAnimatedNode::stopped() { m_playing.stop(false); }

void CAnimatedNode::run(float seconds) {
    m54 = m50 <= m_share;
    m_tree->m14A ? m_playing.back(seconds) : m_playing.forward(seconds);
    find_mover();
    CAnimTreeNode::run(seconds);
}

void CAnimatedNode::find_mover() {
    static const StringId kControl("Anim Control"), kRoot("DC_Root Controlled");
    if (!m56) return;
    m57 = m58 = false;
    const Action* const action = m_playing.m28;
    if (!action) return;
    m57 = action->flags & Action::kMovesIt;
    if (m57)
        if (NamedValues* const says = action->arguments(kControl, m_playing.m14)) says->get(kRoot.hash(), &m57);
    m58 = action->flags & Action::kTurnsIt;
    if (m57 || m58) {
        m_tree->m144 = this;
        m_tree->m148 = m57;
        m_tree->m149 = m58;
    } else if (m_tree->m144 == this) {
        m_tree->no_mover();
    }
}

bool CAnimatedNode::may_play(ActionRequest& request) const {
    static const StringId kPriority("Priority"), kTweak("Tweak Animation Priority");
    if (!request.action) request.action = m_tree->animation()->find_action(m_part->name, request.name, true);
    if (!request.action) return false;
    const Action* const now = m_playing.m28;
    if (!now || !m_runs || request.flags & kAgain) return true;
    if (now == request.action || (request.flags & kOnlyRound && now->m04 != Action::kRepeats)) return false;
    int32_t own = now->m08;
    if (NamedValues* const says = now->arguments(kTweak, m_playing.m14)) says->get(kPriority.hash(), &own);
    return own <= request.action->m08 || (request.flags & kOnlyAfter && (request.from.empty() || request.from == m94));
}

uint32_t CAnimatedNode::play(ActionRequest& request) {
    request.action = m_tree->animation()->find_action(m_part->name, request.name, true);
    const Action *const action = request.action, *const now = m_playing.m28;
    if (!action) return 0;
    if (now == action && !(request.flags & kAgain)) return 4;
    float seconds = request.seconds;
    if (seconds < 0.0f) seconds = now && now->flags & Action::kNextAtOnce ? 0.0f : action->m14;
    play(seconds, *action, request.flags);
    m94 = request.name;
    m_playing.start(action, request.flags, request.frame);
    return m_runs ? 3 : 2;
}

void CAnimatedNode::tell(ActionMoment when, int16_t kind, NamedValues* arguments) {
    const CAnimationComponent* const its = m_tree->animation();
    ActionListener* const to = its ? its->m_listener : nullptr;
    if (to && m54 && m55 && m_tree->m100 & 1u << static_cast<uint32_t>(when)) to->happened(kind, arguments, *this);
}

void CAnimatedNode::set_frame(float frame) {
    if (m_animation) m_animation->set_frame(frame);
}

void CAnimatedNode::action_stopped(const Action& action) {
    if (m_tree->m144 == this) m_tree->no_mover();
    CAnimationComponent* const its = m_tree->animation();
    if (!its || (!m57 && !m58)) return;
    its->keep_motion(action);
    its->mA4 |= kMotionTurn;
    its->mAC = 0.0f;
}

void CAnimatedNode::action_ended(const Action& action) { m_tree->m_ended.push_back({false, this, &action}); }

// FIX (A): an action without that animation leaves the joints at rest. The original reads through null.
void CAnimatedNode::play(float seconds, KeptAnimation* animation, uint32_t flags) {
    if (!m_animation) return;
    m_tree->m_player->m_starts_over = true;
    m_animation->play(seconds, animation ? animation->m_animation.m_object.get() : nullptr);
    if (flags & 0x20) m_animation->m_turns_with_parent = true;
}

void CAnimatedNode::play(float seconds, const Action& action, uint32_t flags) { play(seconds, action.animation(StringId("Default")), flags); }

void CSkeletalMultiAnimation::play(float seconds, const Action& action, uint32_t flags) {
    mA8 = false;
    mA4 = seconds;
    choose(action);
    play(seconds, mA0, flags);
}

void CSkeletalMultiAnimation::choose(const Action& action) { mA0 = action.animation(StringId("Default")); }

// An action that lacks the one for where she aims plays "Default", and then the node says that she aims nowhere.
void CSamusBaseAnimationNode::choose(const Action& action) {
    static const StringId kAims[] = {StringId("Default"), StringId("up"), StringId("frontup"), StringId("front"), StringId("frontdown"), StringId("down")};
    static const StringId kRecoils[] = {StringId("recoil"), StringId("recoilup"), StringId("recoilfrontup"), StringId("recoilfront"), StringId("recoilfrontdown"), StringId("recoildown")};
    mA0 = nullptr;
    uint8_t to = kAimNone;
    const CEntity* const samus = action.animations.size() > 1 && m_tree->animation() ? m_tree->animation()->entity : nullptr;
    if (auto* const aim = samus ? dynamic_cast<CAimComponent*>(samus->way(Way::kAim)) : nullptr) {
        const auto* const gun = dynamic_cast<const CGunComponent*>(samus->way(Way::kGun));
        const bool fires = gun && gun->fires();
        aim->find_direction();
        to = aim->m_direction;
        const bool has_name = to > kAimNone && to <= kAimDown;
        if (fires) mA0 = action.animation(kRecoils[has_name && aim->m_state == AimState::kUsual ? to : 0]);
        if (!mA0 && has_name && !(fires && aim->m_state != AimState::kUsual)) mA0 = action.animation(kAims[to]);
    }
    m_aims = mA0 ? to : uint8_t(kAimNone);
    if (!mA0) mA0 = action.animation(kAims[0]);
}

void CSkeletalMultiAnimation::run(float seconds) {
    if (const Action* const action = m_playing.m28) {
        KeptAnimation* const before = mA0;
        if (action->animations.size() > 1) choose(*action);
        if (mA0 != before) {
            play(mA8 ? action->m14 : mA4, mA0, 0);
            set_frame(canonical(m_playing.m10 * 30.0f));
        }
        mA8 = true;
    }
    CAnimatedNode::run(seconds);
}

CAnimTreeControl::CAnimTreeControl() = default;
CAnimTreeControl::~CAnimTreeControl() = default;

void CSkeletalAnimationNode::make() { m_animation = m_tree->m_player->own(std::make_unique<MixedAnimation>(*m_tree->m_player)); }

// This one jumps to a new animation instead of passing over.
void CSimpleSkeletalAnimationNode::make() { m_animation = m_tree->m_player->own(std::make_unique<PlayedAnimation>(*m_tree->m_player)); }

void CNodeFilterNode::make() { m_halves = m_tree->m_player->own(std::make_unique<AnimationHalves>(m_tree->m_player.get())); }

void CBoneControl::make() {
    m_control = std::make_unique<JointControl>();
    m_control->m_player = m_tree->m_player.get();
    m_tree->m_player->m_controls.push_back(m_control.get());
}

void CLookAtPosControl::make() {
    CBoneControl::make();   // the original has it inline
    m_control->m52 = false;
    m_control->m_space = JointControl::kWorld;
}

void CAnimTreeControl::step(float seconds) {
    if (!(m_control->m04 > 0.0f)) return;
    if (m18 && m1C <= 0.0f) {
        m1C = 0.0f;
        m18 = false;
        turn_off();
    } else {
        bend(seconds);
        if (m1C > 0.0f) m1C = canonical(m1C - seconds);
    }
    m_tree->m_player->m_changed = true;
}

void CAnimTreeControl::turn_on() {
    if (crt::gt_or_nan(m_control->m04, 0.0f)) return;
    m_runs = true;
    started();
}

void CAnimTreeControl::turn_off() {
    if (crt::le_or_nan(m_control->m04, 0.0f)) return;
    m_runs = false;
    stopped();
}

void CAnimTreeControl::started() { m_control->m04 = 1.0f; }
void CAnimTreeControl::stopped() { m_control->m04 = 0.0f; }

void CBoneControl::set_text(const StringId& name, const char* to) {
    if (name == StringId("Bone")) {
        m_joint = StringId(to);
        m_control->m4C = static_cast<int32_t>(m_joint.hash());
    }
    if (name == StringId("Space")) m_control->m_space = number_of(to, kSpaces);
}

void CBoneControl::set_flag(const StringId& name, bool to) {
    if (name == StringId("Translation")) m_control->m52 = to;
    if (name == StringId("Add")) m_control->m53 = to;
}

void CBoneControl::fade(float seconds, bool out) {
    if (crt::le_or_nan(seconds, 0.0f)) {
        m_control->m04 = out ? 0.0f : 1.0f;
        return;
    }
    m30 = out;
    m34 = 0.0f;
    m38 = seconds;
    if (lasts(seconds)) m3C = true;
}

void CBoneControl::started() { fade(m28, false); }
void CBoneControl::stopped() { fade(m2C, true); }

void CBoneControl::step(float seconds) {
    if (m3C) {
        m34 = canonical(m34 + seconds);
        if (m34 > m38) {
            m34 = m38;
            m3C = false;
        }
        const float share = lasts(m38) ? canonical(m34 / m38) : 1.0f;
        m_control->m04 = m30 && lasts(m38) ? canonical(1.0f - share) : share;
    }
    CAnimTreeControl::step(seconds);
}

void CLookAtPosControl::set_text(const StringId& name, const char* to) {
    if (name == StringId("LookAxis"))
        m58 = number_of(to, kAxes);
    else if (name == StringId("UpAxis"))
        m5A = number_of(to, kAxes);
    else
        CBoneControl::set_text(name, to);
}

void CLookAtPosControl::look_at(const Vector3& place, float speed) {
    m40[0] = canonical(place.x + m5C[0]), m40[1] = canonical(place.y + m5C[1]), m40[2] = canonical(place.z + m5C[2]);
    m78 = speed <= 0.0f ? m74 : speed;
    if (m_control->m04 <= 0.0f) std::copy_n(m40, 3, m40 + 3);
}

// FIX (A): one that looks on after its model went takes itself to be at 0, 0, 0.
void CLookAtPosControl::bend(float seconds) {
    Matrix joint = scale_matrix(1, 1, 1);
    if (DrawnModel* const drawn = m_tree->model(); drawn && drawn->model()) drawn->joint_place(m_joint, joint);
    const Vector3 eye{joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};

    const float off[3] = {m40[0] - m40[3], m40[1] - m40[4], m40[2] - m40[5]};
    const float far = canonical(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]);
    if (m78 <= 0.0f || std::bit_cast<int32_t>(far) < 0x3F800000) {
        std::copy_n(m40, 3, m40 + 3);
    } else {
        const float step = canonical(m78 * seconds), share = step <= 0.0f ? 0.0f : step >= 1.0f ? 1.0f : step;
        for (int i = 0; i < 3; ++i) m40[3 + i] = canonical(m40[3 + i] + off[i] * share);
    }
    Vector3 target{m40[3], m40[4], m40[5]};

    const float up = m5C[4], down = m5C[5], turn = m5C[3];
    const bool is_held = up < down, is_turned = turn != 0.0f;
    if (is_held || is_turned) {
        const float side = m_tree->m_entity->place.m_angles.y > 0.0f ? 1.0f : -1.0f;
        Vector3 way{target.x - eye.x, target.y - eye.y, target.z - eye.z};
        float length = canonical(std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z));
        if (length != 0.0f) way = {way.x / length, way.y / length, way.z / length};
        if (length <= 800.0f) length = 800.0f;
        // That way, turned about z.
        const auto look = [&](float angle) {
            float sine, cosine;
            table_sin_cos(canonical(angle * 0x1.45f306p+5f), sine, cosine);   // 256 / (2 pi)
            way = {canonical(way.x * cosine - sine * way.y), canonical(way.x * sine + cosine * way.y), way.z};
            target = {canonical(eye.x + way.x * length), canonical(eye.y + way.y * length), canonical(eye.z + way.z * length)};
        };
        if (is_held) {
            float below = crt::f32_acos(way.x * side + way.y * 0.0f + way.z * 0.0f);
            if (way.x * 0.0f + way.y + way.z * 0.0f > 0.0f) below = -below;
            if (up > below || down < below) {
                const float edge = up > below ? up : down;
                way = {side, 0.0f, 0.0f};
                look(side < 0.0f ? edge : -edge);
            }
        }
        if (is_turned) look(turn * side);
    }
    m_control->m0C = look_matrix(eye, target, m58, m5A);
}

}  // namespace msr::game
