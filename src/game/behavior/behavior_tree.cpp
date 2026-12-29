#include "game/behavior/behavior_tree.h"

#include <algorithm>

#include "game/data/file_reader.h"
#include "game/file/devices.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/reflection/read_value.h"
#include "game/world/ai_component.h"

namespace msr::game {

using enum BehaviorStatus;

BehaviorTreeFiles* g_behavior_tree_files = nullptr;

constinit CClass CBehaviorTree::s_class = a_class<CBehaviorTree, CTypedObject>("CBehaviorTree");
void CBehaviorTree::declare(Declare<CBehaviorTree>& d) { d.told<&CBehaviorTree::add_behavior>("AddBehavior", "so"); }

void CBehaviorTree::add_behavior(MemoryStream&) { log_once("A node that a script adds to a behavior tree isn't ported: AddBehavior"); }

namespace {
// A node with the same fields, and nothing else. @ 0x00275974
std::unique_ptr<CBehavior> with_fields_of(const CBehavior& node) {
    std::unique_ptr<CBehavior> made(static_cast<CBehavior*>(node.get_class()->code->create()));
    for (const Field& field : *node.get_class()->fields)
        if (field.set) field.set(*made, field.get(node));
    return made;
}

}  // namespace

std::unique_ptr<CBehavior> copy_of(const CBehavior& node, CBehaviorTree& tree) {
    std::unique_ptr<CBehavior> made = with_fields_of(node);
    node.copy_to(*made, tree);
    return made;
}

namespace {
constexpr int kDeepest = 100;   // ours alone: no tree of the game comes near it

const Field* field_of(const CClass& type, uint32_t hash) {
    const auto found = std::ranges::find(*type.fields, hash, [](const Field& each) { return each.name.hash(); });
    return found == type.fields->end() ? nullptr : &*found;
}

// FIX (A): null for what the original can't read either: a class or a field that there isn't, and a file that is cut off. @ 0x00289404
std::unique_ptr<CBehavior> read_node(data::FileReader& from, int depth) {
    const auto id = from.take<uint32_t>();
    const auto fields = from.take<int32_t>();
    const CClass* const type = from.good() && depth <= kDeepest ? class_table().find(id) : nullptr;
    if (!type || !type->code->create || !type->derives_from(&CBehavior::s_class)) return nullptr;
    std::unique_ptr<CBehavior> node(static_cast<CBehavior*>(type->code->create()));
    for (int32_t i = 0; i < fields; ++i) {
        const Field* const field = field_of(*type, from.take<uint32_t>());
        if (!field) return nullptr;
        const Value value = read_value(from, letter_of(field->initial));
        if (!from.good()) return nullptr;
        if (field->set) field->set(*node, value);
    }
    const auto children = from.take<int32_t>();
    for (int32_t i = 0; i < children; ++i) {
        std::unique_ptr<CBehavior> child = read_node(from, depth + 1);
        if (!child) return nullptr;
        node->add(std::move(child));
    }
    return from.good() ? std::move(node) : nullptr;
}
}  // namespace

void CBehaviorTree::belong_to(CEntity* creature) {
    m_entity = creature;
    if (m_root) m_root->belong_to(creature);
}

BehaviorStatus CBehaviorTree::run(float delta, CBehavior& node, BehaviorStatus status) {
    if (status == kInvalid) node.begin();
    if (status == kInvalid || status == kRunning) status = node.run(delta);
    else if (status == kAborting) status = node.abort();
    if (status == kSuccess || status == kFailed || status == kAborted) node.ends(status);
    return status;
}

void CBehaviorTree::step(float delta) {
    if (std::ranges::none_of(m_tasks, [](const Task& task) { return !task.node; })) m_tasks.push_back({kInvalid, nullptr});
    for (int i = 0; i < kMostInStep && !m_tasks.empty(); ++i) {
        const auto [was, node] = m_tasks.front();
        m_tasks.pop_front();
        if (!node) return;
        const BehaviorStatus status = was == kInvalid || was == kRunning || was == kAborting ? run(delta, *node, was) : was;
        auto* const parent = static_cast<CBehavior*>(node->m_parent.get());
        if (status == kSuccess || status == kFailed) {
            if (parent) parent->child_ended(*node, status);
        } else if (status == kAborted) {
            if (parent) parent->child_aborted(*node);
        } else {
            m_tasks.push_back({status, node});
        }
    }
}

void CBehaviorTree::happened(int16_t kind, NamedValues* arguments) {
    for (const Task& task : m_tasks)
        if (task.node) task.node->happened(kind, arguments);
}

void CBehaviorTree::stop() {
    for (const Task& task : m_tasks)
        if (task.node) task.node->ends(kAborted);
    m_tasks.clear();
}

bool CBehaviorTree::begin(CBehavior* node) {
    if (node) m_tasks.push_front({kInvalid, node});
    return node;
}

bool CBehaviorTree::go_on(const CBehavior& node, BehaviorStatus status) {
    const auto its = std::ranges::find(m_tasks, &node, &Task::node);
    if (its == m_tasks.end()) return false;
    CBehavior* const found = its->node;
    m_tasks.erase(its);
    m_tasks.push_front({status, found});
    return true;
}

bool CBehaviorTree::abort(CBehavior* node) {
    const auto its = std::ranges::find(m_tasks, node, &Task::node);
    if (its == m_tasks.end()) return false;
    const bool at_once = its->status == kInvalid;
    m_tasks.erase(its);
    if (!at_once) m_tasks.push_front({kAborting, node});
    return at_once;
}

// Left out: a value that is a vector is passed over.
bool BehaviorTreeFile::read(data::Bytes file) {
    if (file.size() < 8) return false;
    data::FileReader from(file, 8);
    const uint32_t section = CAIComponent::section();
    values.section(section);
    const auto count = from.take<int32_t>();
    for (int32_t i = 0; i < count && from.good(); ++i) {
        const char* const text = from.text();
        const StringId name(text);
        switch (text[0]) {                           // of what kind it is
            case 'i': values.set(section, name, from.take<int32_t>()); break;
            case 'f': values.set(section, name, from.take<float>()); break;
            case 'b': values.set(section, name, from.flag()); break;
            case 's': case 'e': values.set(section, name, String(from.text())); break;
            case 'v': values.set(section, name, from.take<Vector3>()); break;
            case 'u': from.spoil(); break;           // FIX (A): the original goes on at the file's beginning (0x001D0E40)
        }
    }
    if (from.good()) root = read_node(from, 0);
    return root != nullptr;
}

BehaviorTreeFiles::BehaviorTreeFiles(const file::Registry& devices) : m_devices(&devices) { g_behavior_tree_files = this; }
BehaviorTreeFiles::~BehaviorTreeFiles() { g_behavior_tree_files = nullptr; }

BehaviorTreeFile* BehaviorTreeFiles::find(const StringId& path) {
    for (const auto& each : m_files)
        if (each->path == path) return each.get();
    return nullptr;
}

void BehaviorTreeFiles::use(const StringId& path) {
    BehaviorTreeFile* its = find(path);
    if (!its) {
        file::FilePtr file;
        if (!m_devices->open_file(path.c_str(), &file)) return;
        auto made = std::make_unique<BehaviorTreeFile>(path);
        if (!made->read(file->bytes())) {
            log_once("A behavior tree is damaged, or has a node that isn't ported: " + std::string(path.c_str()));
            return;
        }
        its = m_files.emplace_back(std::move(made)).get();
    }
    ++its->uses;
}

void BehaviorTreeFiles::let_go(const StringId& path) {
    if (BehaviorTreeFile* const its = find(path); its && --its->uses == 0) std::erase_if(m_files, [its](const auto& each) { return each.get() == its; });
}

std::unique_ptr<CBehaviorTree> BehaviorTreeFiles::make(const StringId& path) {
    const BehaviorTreeFile* const file = find(path);
    if (!file) return nullptr;
    auto made = std::make_unique<CBehaviorTree>();
    made->m_root = copy_of(*file->root, *made).release();
    return made;
}

}  // namespace msr::game
