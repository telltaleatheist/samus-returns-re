#include "game/reflection/class_table.h"

namespace msr {

ClassTable::~ClassTable() {
    for (Node* node : buckets_)
        while (node) {
            Node* const next = node->next;
            delete node;
            node = next;
        }
}

void ClassTable::add(const CClass* type) {
    const StringId name(type->name);
    Node*& bucket = buckets_[name.hash() % buckets_.size()];
    bucket = new Node{name, type, bucket};
}

const CClass* ClassTable::find(uint32_t hash) const {
    if (buckets_.empty()) return nullptr;
    const Node* node = buckets_.begin()[hash % buckets_.size()];
    while (node && node->name.hash() != hash) node = node->next;
    return node ? node->record : nullptr;
}

}  // namespace msr
