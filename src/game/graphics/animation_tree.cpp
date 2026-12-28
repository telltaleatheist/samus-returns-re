#include "game/graphics/animation_tree.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

#include "game/graphics/model_in_pass.h"
#include "game/reflection/class_table.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"

namespace msr::game {
namespace {

void left_out(const StringId& type) {
    static std::set<std::string> named;
    if (named.insert(type.c_str()).second)
        std::fprintf(stderr, "Left out of an animation tree, as its class isn't ported or is no part of one: %s\n", type.c_str());
}

// Inline at 0x001EA0BC, for nodes and for controls.
template <class T>
std::unique_ptr<T> made(const AnimationTreeFile::Part& part) {
    const CClass* const type = class_table().find(part.type);
    if (type && type->code->create && type->derives_from(&T::s_class)) return std::unique_ptr<T>(static_cast<T*>(type->code->create()));
    left_out(part.type);
    return nullptr;
}

// The prime that 0x001B31D0 and 0x001B2CFC give: the count itself, or the next, and 3 for 0.
uint32_t prime_from(uint32_t count) {
    if (count < 2) return 3;
    const auto is_prime = [](uint32_t number) {
        for (uint32_t i = 2; i * i <= number; ++i)
            if (number % i == 0) return false;
        return true;
    };
    while (!is_prime(count)) ++count;
    return count;
}

}  // namespace

AnimationTree::AnimationTree(const AnimationTreeFile& file)
    : m_player(std::make_unique<AnimationPlayer>()), m_by_name(prime_from(static_cast<uint32_t>(file.nodes.size()))), m_file(&file) {
    for (const AnimationTreeFile::Part& part : file.nodes) {
        CAnimTreeNode* const node = made<CAnimTreeNode>(part).release();
        if (!node) continue;
        node->begin(part, *this);
        m_by_name.add(part.name, node);
        if (is_a(*node, &CAnimatedNode::s_class)) m_animated.push_back(static_cast<CAnimatedNode*>(node));
    }
    for (const AnimationTreeFile::Part& part : file.controls) {
        auto control = made<CBoneControl>(part);
        if (!control) continue;
        control->begin(part, *this);
        m_controls.push_back(std::move(control));
    }
    for (const AnimationTreeFile::Hanging& hanging : file.hangs) {
        CAnimTreeNode *const from = node(hanging.from), *const hung = node(hanging.node);
        if (!from || !hung) continue;
        from->hang(*hung);
        AnimationPart *const part = hung->pose_part(), *const whole = from->pose_part();
        if (part && whole) whole->add(part);
    }
    hang_root();
    m_share = 1.0f;
    name_nodes();
}

AnimationTree::~AnimationTree() {
    for (auto* at = m_by_name.first(); at; at = at->next) delete at->value;
}

CBoneControl* AnimationTree::control(const StringId& name) const {
    for (const auto& each : m_controls)
        if (each->m_part && each->m_part->name == name) return each.get();
    return nullptr;
}

CAnimTreeNode* AnimationTree::node(const StringId& name) const {
    const auto* const at = m_by_name.find(name);
    return at ? at->value : nullptr;
}

void AnimationTree::belong_to(CEntity& entity) {
    m_entity = &entity;
    if (!entity.way(Way::kModelUpdater)) return;
    if (DrawnModel* const drawn = model()) drawn->move_by(*m_player);
    configure();
    share_out();
    for (const auto& control : m_controls) control->take_arguments();
}

CAnimationComponent* AnimationTree::animation() const { return m_entity ? animation_of(*m_entity) : nullptr; }

DrawnModel* AnimationTree::model() const {
    CComponent* const its = m_entity ? m_entity->way(Way::kModelUpdater) : nullptr;
    return its ? its->drawn_model() : nullptr;
}

const AnimationTree::Named* AnimationTree::named(const StringId& name) const {
    for (const auto& one : m_named)
        if (one->name == name) return one.get();
    return nullptr;
}

bool AnimationTree::play(const Named& nodes, const StringId& name, float seconds, uint32_t flags, int32_t frame, const CAnimatedNode* from) {
    ActionRequest request{.name = name, .flags = flags, .seconds = seconds, .frame = frame};
    if (from && flags & kOnlyAfter) request.from = from->m94;
    uint32_t answer = 0;
    for (CAnimatedNode* const node : nodes.nodes)
        if (node->may_play(request)) answer |= node->play(request);
    return answer & 1;
}

bool AnimationTree::play_again(float seconds, uint32_t flags) {
    const Named* const whole = named(StringId("FullBody"));
    bool any = false;
    if (whole)
        for (const CAnimatedNode* const node : m_animated)
            if (node->m_runs) any |= play(*whole, node->m94, seconds, flags | 0x100, 0, nullptr);
    return any;
}

const ActionCall::Span* AnimationTree::tag(const StringId& name, CAnimatedNode** in) const {
    for (CAnimatedNode* const node : m_animated)
        if (const Action* const action = node->m_runs ? node->m_playing.m28 : nullptr)
            if (const ActionCall::Span* const span = action->call(name, node->m_playing.m14)) {
                if (in) *in = node;
                return span;
            }
    if (in) *in = nullptr;
    return nullptr;
}

bool AnimationTree::plays(const char* part, bool unless_over) const {
    for (const CAnimatedNode* const node : m_animated) {
        const Action* const action = node->m_runs ? node->m_playing.m28 : nullptr;
        if (!action || action->name.empty() || !std::strstr(action->name.c_str(), part)) continue;
        if (!unless_over || action->m04 == Action::kRepeats || action->seconds != node->m_playing.m10) return true;
    }
    return false;
}

void AnimationTree::start_again() {
    reset();
    share_out();
}

void AnimationTree::clear() {
    m_runs = false;
    m_share = 1.0f;
}

// FIX (A): a tree without a root has only its controls. The original reads through null.
// FIX (A): what ends while the followers start may make the list longer. The original then goes on in the old one, past its end.
void AnimationTree::step(float seconds, bool back) {
    m148 = m149 = false;
    m14A = back;
    if (!m_nodes.empty()) m_nodes[0]->step(seconds);
    for (size_t i = 0; i < m_ended.size(); ++i) {
        const Ended one = m_ended[i];
        if (CAnimationComponent* const its = animation()) its->go_on(*one.action, *one.node);
    }
    m_ended.clear();
    for (const auto& control : m_controls) control->step(seconds);
}

void AnimationTree::hang_root() {
    CAnimTreeNode* const root = node(m_file->root);
    if (!root) return;
    hang(*root);
    set_share(1.0f, 0);
    if (AnimationPart* const part = root->pose_part()) m_player->add(part);
}

// Each by its own name. When none is the whole body but there is a lower and an upper half, those two are, in that order.
void AnimationTree::name_nodes() {
    const StringId whole("FullBody"), upper("Top"), lower("Bottom");
    CAnimatedNode *above = nullptr, *below = nullptr;
    bool is_whole = false;
    for (CAnimatedNode* const node : m_animated) {
        const StringId& name = node->m_part->name;
        is_whole |= name == whole;
        if (!above && name == upper) above = node;
        if (!below && name == lower) below = node;
        m_named.push_back(std::make_unique<Named>(Named{{node}, name}));
    }
    if (!is_whole && above && below) m_named.push_back(std::make_unique<Named>(Named{{below, above}, whole}));
}

}  // namespace msr::game
