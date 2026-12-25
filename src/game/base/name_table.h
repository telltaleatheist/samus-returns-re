// The engine's hash table by text, which also keeps the order things were added in. docs/menus.md, "Picture sheets".
#pragma once
#include <cstdint>
#include <cstring>

#include "game/base/list.h"
#include "game/base/string.h"

namespace msr {

template <class V>
class NameTable {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;
    static constexpr uint32_t kBuckets = 11;             // of every one seen

    struct Node {
        static constexpr uint32_t k3dsSize = 0x24;
        String name;                                     // +0x00
        V value;                                         // +0x14
        Node* next;                                      // +0x18, added after it
        Node* previous;                                  // +0x1C, added before it
        Node* next_in_bucket;                            // +0x20
    };

    NameTable() = default;
    ~NameTable() {
        for (Node* node = first_; node;) {
            Node* const next = node->next;
            delete node;
            node = next;
        }
    }
    NameTable(const NameTable&) = delete;
    NameTable& operator=(const NameTable&) = delete;

    uint32_t size() const { return count_; }
    Node* first() const { return first_; }

    // Null for "" and for a string without text, whatever was added.
    Node* find(const String& name) {                     // @ 0x001EE9B4, and inline in 0x0044A244, 0x004A31F0
        return *name.c_str() ? find_any(name) : nullptr;
    }
    // Does nothing when the name is there. FIX (A): a string without text is an empty name; the original reads through null.
    void add(const String& name, const V& value) {       // inline in 0x00449F74, 0x0044A58C, 0x004A3060
        if (find_any(name)) return;
        Node*& bucket = bucket_of(name);
        Node* const node = new Node{name, value, nullptr, last_, bucket};
        bucket = node;
        (last_ ? last_->next : first_) = node;
        last_ = node;
        ++count_;
    }

    // False when the name isn't there.
    bool remove(const String& name) {                    // inline in 0x0044B8E8, 0x004A2F00
        Node** at = &bucket_of(name);
        while (*at && !is_named(**at, name)) at = &(*at)->next_in_bucket;
        Node* const node = *at;
        if (!node) return false;
        *at = node->next_in_bucket;
        (node->previous ? node->previous->next : first_) = node->next;
        (node->next ? node->next->previous : last_) = node->previous;
        delete node;
        --count_;
        return true;
    }

 private:
    static bool is_named(const Node& node, const String& name) {   // @ 0x001D1534, which answers 0 for yes
        return node.name.hash() == name.hash() && node.name == name.c_str();
    }
    Node*& bucket_of(const String& name) {
        uint32_t hash = 0;
        for (const char* c = name.c_str(); *c; ++c) {
            hash = hash * 16 + uint8_t(*c);
            if (hash & 0xF0000000u) hash = (hash ^ (hash >> 24 & 0xF0)) & 0x0FFFFFFFu;
        }
        return buckets_[hash % kBuckets];
    }
    Node* find_any(const String& name) {
        Node* node = bucket_of(name);
        while (node && !is_named(*node, name)) node = node->next_in_bucket;
        return node;
    }

    // +0x00 not kept, 4 bytes: 0 in every one seen; nothing seen reads it
    List<Node*> buckets_{kBuckets};                      // +0x04, as many as were used so far
    Node* last_ = nullptr;                               // +0x1C
    Node* first_ = nullptr;                              // +0x20
    uint32_t count_ = 0;                                 // +0x24
    // +0x28 not kept, 1 byte: the tag its memory is counted under
};

}  // namespace msr
