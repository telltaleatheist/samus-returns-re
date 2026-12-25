// Our animation trees on the requests of tests/graphics/animation_trees.py, which has the original's side. stdin: a command to a line;
// stdout: what each answers, then the tree, all of it.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "game/file/pack_manager.h"
#include "game/graphics/animation_tree.h"

#include "printing_cartridge.h"

using namespace msr;
using namespace msr::game;

namespace {

unsigned bits(float value) { return std::bit_cast<uint32_t>(value); }

void show_matrix(const Matrix& matrix) {
    for (const auto& row : matrix.rows)
        for (const float number : row) std::printf(" %08x", bits(number));
}

void show_part(const char* what, const AnimationTreeFile::Part& part) {
    std::printf("%s %s %s", what, part.name.c_str(), part.type.c_str());
    for (const auto& entry : part.arguments.entries) std::printf(" %s%c%u", entry.name.c_str(), entry.kind, entry.place);
    std::printf(" ");
    MemoryStream copy;
    copy.write(part.arguments.values);
    copy.move_to(0);
    for (uint8_t byte; copy.read(&byte, 1);) std::printf("%02x", byte);
    std::printf("\n");
}

const char* name_of(const CAnimTreeNode* node, const AnimationTree& tree) {
    return !node ? "none" : node == &tree ? "tree" : node->m_part->name.c_str();
}

int index_of(const AnimationPart* part, const AnimationTree& tree) {
    const auto& all = tree.m_player->m_animations;
    return static_cast<int>(std::find_if(all.begin(), all.end(), [part](const auto& one) { return one.get() == part; }) - all.begin());
}

void show_hung(const CAnimTreeNode& node, const AnimationTree& tree) {
    for (size_t i = 0; i < node.m_nodes.size(); ++i) std::printf(" %s:%08x", name_of(node.m_nodes[i], tree), bits(node.m_shares[i]));
    std::printf(" %08x", bits(node.m_share));
}

void show_node(const CAnimTreeNode& node, const AnimationTree& tree) {
    std::printf("node %s %s %d %d %s", name_of(&node, tree), node.get_class()->name, node.m_tree == &tree, node.m_runs, name_of(node.m_parent, tree));
    show_hung(node, tree);
    if (const auto* const n = dynamic_cast<const CNodeFilterNode*>(&node)) std::printf(" part %d", index_of(n->m_halves, tree));
    if (const auto* const n = dynamic_cast<const CAnimatedNode*>(&node)) {
        const auto& p = n->m_playing;
        std::printf(" %08x %02x%02x%02x%02x%02x %08x %08x %d %08x %08x %08x %08x %08x %08x %08x %08x %d %d %s ", bits(n->m50), n->m54, n->m55, n->m56, n->m57, n->m58, bits(p.m04),
                    bits(p.m08), p.m0C, bits(p.m10), p.m14, bits(p.m18), bits(p.m1C), p.m20, p.m24, p.m28 != nullptr, p.m2C != nullptr, p.m30 == n, p.m34.get() == n,
                    n->m94.c_str());
        if (n->m_animation)
            std::printf("part %d", index_of(n->m_animation, tree));
        else
            std::printf("part none");
    }
    if (const auto* const n = dynamic_cast<const CSkeletalMultiAnimation*>(&node)) std::printf(" %08x %08x %d", n->mA0 != nullptr, bits(n->mA4), n->mA8);
    if (const auto* const n = dynamic_cast<const CSamusBaseAnimationNode*>(&node)) std::printf(" %d", n->m_aims);
    std::printf("\n");
}

void show_control(const CBoneControl& control, const AnimationTree& tree) {
    const auto& joined = tree.m_player->m_controls;
    const JointControl& bends = *control.m_control;
    std::printf("control %s %s %d %d %d %08x %d %s %08x %08x %08x %08x %d %08x %d", control.m_part->name.c_str(), control.get_class()->name, control.m_tree == &tree, control.m_runs,
                control.m18, bits(control.m1C), static_cast<int>(std::find(joined.begin(), joined.end(), &bends) - joined.begin()), control.m_joint.c_str(), bits(control.m28),
                bits(control.m2C), bits(control.m34), bits(control.m38), control.m3C, bits(bends.m04), bends.m_player == tree.m_player.get());
    show_matrix(bends.m0C);
    std::printf(" %08x %02x%02x", bends.m4C, bends.m52, bends.m53);
    if (const auto* const c = dynamic_cast<const CLookAtPosControl*>(&control)) {
        for (const float number : c->m40) std::printf(" %08x", bits(number));
        for (const float number : c->m5C) std::printf(" %08x", bits(number));
        std::printf(" %08x %08x %02x%02x", bits(c->m74), bits(c->m78), bends.m_space & 0xFF, bends.m_space >> 8);
    }
    std::printf("\n");
}

void show_within(const AnimationGroup& group, const AnimationTree& tree) {
    for (const AnimationPart* const part : group.m_parts) std::printf(" %d", index_of(part, tree));
}

void show(const AnimationTree& tree) {
    const AnimationTreeFile& file = *tree.m_file;
    std::printf("file %s %d %s %u\n", file.name.c_str(), file.uses, file.root.c_str(), file.animated);
    for (const auto& part : file.nodes) show_part("part", part);
    for (const auto& part : file.controls) show_part("bends", part);
    for (const auto& row : file.hangs) std::printf("hangs %s %s\n", row.node.c_str(), row.from.c_str());
    std::printf("tree");
    show_hung(tree, tree);
    std::printf(" %u", tree.m100);
    show_matrix(tree.m104);
    std::printf(" %08x%02x%02x%02x\n", tree.m144 ? 1u : 0u, tree.m148, tree.m149, tree.m14A);
    for (const auto* node = tree.m_by_name.first(); node; node = node->next) show_node(*node->value, tree);
    for (const auto& control : tree.m_controls) show_control(*control, tree);
    std::printf("animated");
    for (const CAnimatedNode* const node : tree.m_animated) std::printf(" %s", name_of(node, tree));
    std::printf("\n");
    for (const auto& named : tree.m_named) {
        std::printf("named %s", named->name.c_str());
        for (const CAnimatedNode* const node : named->nodes) std::printf(" %s", name_of(node, tree));
        std::printf("\n");
    }
    const AnimationPlayer& player = *tree.m_player;
    std::printf("player %d %d %d %d %zu", player.m_model != nullptr, player.m_main != nullptr, player.m_changed, player.m_starts_over, player.m_controls.size());
    show_within(player, tree);
    std::printf("\n");
    for (const auto& part : player.m_animations) {
        const auto* const halves = dynamic_cast<const AnimationHalves*>(part.get());
        const auto* const played = dynamic_cast<const PlayedAnimation*>(part.get());
        std::printf("plays %s %d", halves ? "halves" : dynamic_cast<const MixedAnimation*>(played) ? "mixed" : "played", part->m_player == &player);
        if (halves)
            show_within(*halves, tree);
        else
            std::printf(" %08x %08x %08x", played->m_animation != nullptr, bits(played->m_frame), bits(played->m_speed));
        std::printf("\n");
    }
}

}  // namespace

int main() {
    build_classes();
    Cartridge rom("rom:/"), save("data:/");
    std::unique_ptr<file::Files> files;
    std::unique_ptr<AnimationTreeFiles> trees;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name, more;
        words >> what >> name >> more;
        std::vector<uint8_t> data;
        for (size_t i = 0; i + 1 < more.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(more.substr(i, 2), nullptr, 16)));
        if (what == "file") {
            rom.files[name] = {"whole", data};
        } else if (what == "boot") {
            files = file::start_files(&rom, &save);
            std::printf("table %d\n", files->table_read);
            trees = std::make_unique<AnimationTreeFiles>(files->devices);
        } else if (what == "make") {
            const std::unique_ptr<AnimationTree> tree = trees->make(StringId(name.c_str()));
            std::printf("made %d\n", tree != nullptr);
            if (tree) show(*tree);
        } else if (what == "damaged") {
            const std::unique_ptr<uint8_t[]> exact(new uint8_t[data.size()]);   // a sanitizer sees a read past it
            std::copy(data.begin(), data.end(), exact.get());
            AnimationTreeFile file{StringId("damaged")};
            const bool read = file.read({exact.get(), data.size()});
            std::printf("read %d\n", read);
            if (read) AnimationTree{file};
        }
    }
    return 0;
}
