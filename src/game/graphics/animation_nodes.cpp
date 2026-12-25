#include "game/graphics/animation_nodes.h"

#include "game/graphics/animation.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/declare.h"

namespace msr::game {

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

void CAnimTreeNode::hang(CAnimTreeNode& node) {
    node.m_parent = this;
    m_nodes.push_back(&node);
    m_shares.push_back(0.0f);
}

void CAnimatedNode::begin(const AnimationTreeFile::Part& part, AnimationTree& tree) {
    CAnimTreeNode::begin(part, tree);
    m_playing.m34 = ObjectRef(this);
    m_playing.m30 = this;
}

AnimationPart* CAnimatedNode::pose_part() { return m_animation; }
AnimationPart* CNodeFilterNode::pose_part() { return m_halves; }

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
    m_control->m50 = 1;
}

}  // namespace msr::game
