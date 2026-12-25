// The engine's hash table that also keeps the order things were added in. docs/blackboards.md.
#pragma once
#include <cstdint>

#include "game/base/list.h"
#include "game/base/string_id.h"

namespace msr {

inline uint32_t table_hash(uint32_t key) { return key; }
inline uint32_t table_hash(const StringId& key) { return key.hash(); }

template <class K, class V>
struct TableNode {
    static constexpr uint32_t k3dsSize = 0x14;
    K key;                               // +0x00
    V value;                             // +0x04
    TableNode* next;                     // +0x08, added after it
    TableNode* previous;                 // +0x0C, added before it
    TableNode* next_in_bucket;           // +0x10
};

template <class K, class V>
class OrderedTable {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    using Node = TableNode<K, V>;

    explicit OrderedTable(uint32_t buckets) { buckets_.resize(buckets); }
    ~OrderedTable() { clear(); }
    OrderedTable(const OrderedTable&) = delete;
    OrderedTable& operator=(const OrderedTable&) = delete;

    uint32_t size() const { return count_; }
    Node* first() const { return first_; }

    // The one added last with that key, or null.
    Node* find(const K& key) const {                         // inline at 0x0024B420, 0x001A4534
        Node* node = buckets_.begin()[table_hash(key) % buckets_.size()];
        while (node && !(node->key == key)) node = node->next_in_bucket;
        return node;
    }
    // Adds one, also when the key is there already.
    void add(const K& key, const V& value) {                 // inline at 0x0024B060, 0x0024B2C4, 0x001A4534
        Node*& bucket = buckets_.begin()[table_hash(key) % buckets_.size()];
        Node* const node = new Node{key, value, nullptr, last_, bucket};
        bucket = node;
        (last_ ? last_->next : first_) = node;
        last_ = node;
        ++count_;
    }
    // The one that find() gives.
    void remove(const K& key) {                              // inline at 0x00184500, 0x00162FC8
        Node** at = &buckets_.begin()[table_hash(key) % buckets_.size()];
        while (*at && !((*at)->key == key)) at = &(*at)->next_in_bucket;
        Node* const node = *at;
        if (!node) return;
        *at = node->next_in_bucket;
        (node->next ? node->next->previous : last_) = node->previous;
        (node->previous ? node->previous->next : first_) = node->next;
        delete node;
        --count_;
    }
    void clear() {                                           // inline at 0x00114E8C
        for (Node* node = first_; node;) {
            Node* const next = node->next;
            delete node;
            node = next;
        }
        for (Node*& bucket : buckets_) bucket = nullptr;
        first_ = last_ = nullptr;
        count_ = 0;
    }

 private:
    // +0x00 not kept, 4 bytes: 0 in every one seen; nothing seen reads it
    // +0x04 not kept, 4 bytes, the allocator: ours uses new
    // +0x08 not kept, 1 byte: the tag its memory is counted under
    uint32_t count_ = 0;                 // +0x0C
    List<Node*> buckets_;                // +0x10
    Node* last_ = nullptr;               // +0x28
    Node* first_ = nullptr;              // +0x2C
};

}  // namespace msr
