#include "game/graphics/animation.h"

#include <algorithm>
#include <bit>

#include "crt/arm_float.h"
#include "game/graphics/model_motion.h"
#include "game/math/interpolate.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/model_file.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

using crt::canonical;

Matrix* Pose::find(uint32_t name) {
    const auto at = std::find(m_names.begin(), m_names.end(), name);
    return at == m_names.end() ? nullptr : &m_places[size_t(at - m_names.begin())];
}

// FIX (A): a joint without a place, from which the original reads address 0, has one that changes nothing.
void Pose::begin(const Skeleton& skeleton) {
    m_places.clear();
    m_names.clear();
    for (const Joint& joint : skeleton.m_joints) {
        m_names.push_back(joint.m_name.hash());
        m_places.push_back(joint.m_place ? *joint.m_place : scale_matrix(1, 1, 1));
    }
}

const resource::AnimatedJoint* AnimationObject::find(uint32_t name) const {
    for (const resource::AnimatedJoint& joint : m_animation->joints())
        if (joint.joint == name) return &joint;
    return nullptr;
}

void AnimationObject::fill() { m_animation = m_graphics ? m_graphics->animation() : nullptr; }

// FIX (A): a resource that isn't an animation lasts 0 seconds and moves nothing, where the original reads through null.
void LoadedAnimation::set(resource::Resource* resource) {
    if (m_object) {
        m_object.reset();
        m_resource->manager().give_back(m_resource);
    }
    if (!resource) return;
    m_resource = resource;
    m_object = std::make_unique<AnimationObject>();
    m_object->set_resource(resource);
    if (m_object->m_animation)
        resource->add_use();
    else
        m_object.reset();
    m_frames = m_object ? crt::to_s32(m_object->m_animation->length()) : 0;
    m_seconds = canonical(static_cast<float>(m_frames) / m_speed);
}

std::unique_ptr<KeptAnimation> KeptAnimation::load(resource::ResourceManager& resources, const StringId& file) {
    auto made = std::make_unique<KeptAnimation>();
    if (file.empty()) return made;
    made->m_resource = resources.load(file, resource::Group::Graphics, resource::kAnimation);
    if (!made->m_resource) return nullptr;
    made->m_animation.set(made->m_resource);
    return made;
}

KeptAnimation::~KeptAnimation() {
    m_animation.set(nullptr);
    if (m_resource) m_resource->manager().give_back(m_resource);
}

float number_at(const resource::AnimationTrack& track, float frame) {
    if (track.keys.empty()) return track.value;
    // Past its last key a curve goes on as it was before it. Before its first, or with only one, it is no number; no file of the game's gets there.
    size_t first = 0, last = track.keys.size() - 1;
    const resource::AnimationTrack::Key *before = &track.keys[0], *after = &track.keys[last];
    while (first != last) {
        const size_t middle = (first + last) / 2;
        const auto& key = track.keys[middle];
        if (key.frame > frame) {
            after = &key;
            last = middle;
        } else {
            before = &key;
            first = middle + 1;
        }
    }
    return curved(frame - before->frame, after->frame - before->frame, before->value, before->out, after->in, after->value);
}

namespace {
// @ 0x005DF024, 0x005DF06C
Vector3 three_at(const resource::AnimationTrack (&tracks)[3], float frame) { return {number_at(tracks[0], frame), number_at(tracks[1], frame), number_at(tracks[2], frame)}; }
}  // namespace

Matrix joint_at(const resource::AnimatedJoint& joint, float frame) {
    return place_turn_and_scale(three_at(joint.place, frame), three_at(joint.angles, frame), three_at(joint.scale, frame));
}

Matrix joint_moves(const resource::AnimatedJoint& joint, float from, float to, bool place, bool turn) {
    if (!place) {
        const Matrix first = turn_by(three_at(joint.angles, from));
        Matrix back;                                         // @ 0x00522228
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j) back.rows[i][j] = first.rows[j][i];
        return product(back, turn_by(three_at(joint.angles, to)));
    }
    const Matrix back = inverse(joint_at(joint, from));
    if (turn) return product(back, joint_at(joint, to));
    const Vector3 moved = placed(back, three_at(joint.place, to));
    return {{{1, 0, 0, moved.x}, {0, 1, 0, moved.y}, {0, 0, 1, moved.z}, {0, 0, 0, 1}}};
}

void mix(float share, Pose& out, Pose& from, Pose& to) {
    for (size_t i = 0; i < out.m_names.size(); ++i) {
        const Matrix *const a = from.find(out.m_names[i]), *const b = to.find(out.m_names[i]);
        if (a && b) out.m_places[i] = between(*a, *b, share);
    }
}

void PlayedAnimation::step(float seconds) {
    if (m_animation && m_runs) set_frame(m_frame + m_speed * seconds);
}

void PlayedAnimation::set_frame(float frame) {
    if (!m_animation) return;
    const float now = held_between(frame, 0.0f, m_animation->m_animation->length(), m_animation->m_animation->past_end());
    if (m_frame == now) return;
    m_frame = now;
    m_player->m_changed = true;
}

void PlayedAnimation::pose(Pose& pose) {
    if (!m_animation) return;
    const auto move = [&](uint32_t name, const resource::AnimatedJoint* joint) {
        if (Matrix* const place = joint ? pose.find(name) : nullptr) *place = joint_at(*joint, m_frame);
    };
    if (m_only.empty())
        for (const resource::AnimatedJoint& joint : m_animation->m_animation->joints()) move(joint.joint, &joint);
    else
        for (const uint32_t name : m_only) move(name, m_animation->find(name));
}

void PlayedAnimation::play(float, AnimationObject* animation) {
    m_animation = animation;
    m_frame = 0.0f;
    m_turns_with_parent = false;
}

void PlayedAnimation::only(uint32_t joint) { m_only.push_back(joint); }

// FIX (A): nothing for a player whose model is gone, here and below. docs/entities.md, "The model".
void PlayedAnimation::only_from(uint32_t joint) {
    if (!m_player->m_model) return;
    const Joint* const from = m_player->m_model->m_skeleton->find(joint);
    if (!from) return;
    m_only.push_back(joint);
    for (const Joint* const child : from->m_children) only_from(child->m_name.hash());
}

void MixedAnimation::step(float seconds) {
    if (m_mixed != m_mixes_for) {
        m_mixed += seconds;
        if (m_mixed > m_mixes_for) m_mixed = m_mixes_for;
        m_share = canonical(m_mixed / m_mixes_for);
        m_player->m_changed = true;
    }
    PlayedAnimation::step(seconds);
}

// FIX (A): an animation without joints, or whose first the model doesn't have, isn't turned. The original reads through null.
void MixedAnimation::pose(Pose& pose) {
    if (m_begins) {
        m_begins = false;
        m_from = m_last;
    }
    PlayedAnimation::pose(pose);
    if (m_turns_with_parent && m_player->m_model && m_animation && !m_animation->m_animation->joints().empty()) {
        const uint32_t name = m_animation->m_animation->joints()[0].joint;
        const Joint* const joint = m_player->m_model->m_skeleton->find(name);
        Matrix* const place = pose.find(name);
        if (joint && joint->m_parent && place) {
            Matrix back = joint->m_parent->m_in_model, turn = *place;
            for (int row = 0; row < 3; ++row) back.rows[row][3] = turn.rows[row][3] = 0.0f;
            turn = product(inverse(back), turn);
            for (int row = 0; row < 3; ++row) turn.rows[row][3] = place->rows[row][3];
            *place = turn;
        }
    }
    if (std::bit_cast<int32_t>(m_share) < 0x3F800000) mix(m_share, pose, m_from, pose);
    m_last = pose;
}

void MixedAnimation::play(float seconds, AnimationObject* animation) {
    m_begins |= seconds > 0.0f;
    m_mixed = 0.0f;
    m_mixes_for = seconds > 0.0f ? seconds : 0.0f;
    m_share = seconds > 0.0f ? 0.0f : 1.0f;
    PlayedAnimation::play(seconds, animation);
}

bool AnimationGroup::add(AnimationPart* part) {
    m_parts.push_back(part);
    return true;
}

// FIX (A): a joint that hangs from none is counted from the model. The original reads near address 0.
void JointControl::bend(Pose& pose) const {
    Matrix* const place = pose.find(static_cast<uint32_t>(m4C));
    if (!place) return;
    Matrix to = m0C;
    if (m_space == kWorld && m_player->m_model) {
        const ModelObject& model = *m_player->m_model;
        if (const Joint* const joint = model.m_skeleton->find(static_cast<uint32_t>(m4C)))
            to = product(inverse(joint->m_parent ? product(model.m40, joint->m_parent->m_in_model) : model.m40), m0C);
    }
    if (!m52)
        for (int row = 0; row < 3; ++row) to.rows[row][3] = place->rows[row][3];
    if (m53) to = product(to, *place);
    *place = std::bit_cast<uint32_t>(m04) == 0x3F800000 ? to : between(*place, to, m04);
}

// FIX (A): halves that lack one pose what they have. The original reads through null.
void AnimationHalves::pose(Pose& pose) {
    for (size_t i = 0; i < std::min<size_t>(m_parts.size(), 2); ++i) m_parts[i]->pose(pose);
}

AnimationPlayer::~AnimationPlayer() {
    if (m_motion) m_motion->m_player = nullptr;
}

AnimationPlayer::AnimationPlayer(ModelObject& model) : AnimationPlayer() {
    m_main = own(std::make_unique<MixedAnimation>(*this));
    add(m_main);
    m_model = &model;
}

void AnimationPlayer::step(float seconds) {
    for (const auto& animation : m_animations) animation->step(seconds);
}

void AnimationPlayer::pose(Pose& pose) {
    if (!m_parts.empty()) m_parts[0]->pose(pose);
    m_changed = false;
    for (const JointControl* const control : m_controls)
        if (control->m04 > 0.0f) control->bend(pose);
}

bool AnimationPlayer::move(Pose& pose, float seconds, bool held) {
    if (!m_model) return false;
    if (m_starts_over) {
        const std::vector<Joint>& joints = m_model->m_skeleton->m_joints;
        for (size_t i = 0; i < std::min(joints.size(), pose.m_places.size()); ++i)
            if (joints[i].m_at_rest) pose.m_places[i] = *joints[i].m_at_rest;
        m_starts_over = false;
        m_changed = true;
    }
    if (!held) step(seconds);
    if (!m_changed) return false;
    this->pose(pose);
    m_model->m_skeleton->m_settled = false;
    return true;
}

void hang_in(ModelObject& model, Pose& pose) {
    for (Joint& joint : model.m_skeleton->m_joints) {
        const Matrix* const place = pose.find(joint.m_name.hash());
        joint.m_place = place ? place : joint.m_at_rest;
        joint.m_stays = false;
    }
}

}  // namespace msr::game
