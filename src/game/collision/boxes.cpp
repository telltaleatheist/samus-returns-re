#include "game/collision/boxes.h"

#include <utility>

#include "crt/arm_float.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr int kFew = 16;   // as many as are sorted in the simple way

// @ 0x0020A758
float middle(const BoxNode& node, int axis) {
    const Bounds2& b = node.m_bounds;
    return axis == 0 ? canonical(canonical(b.least.x + b.most.x) * 0.5f) : canonical(canonical(b.least.y + b.most.y) * 0.5f);
}

// The C++ library's sort of its time, by a box's middle: written out, because the order of equal ones is its own.
class Sorter {
 public:
    Sorter(BoxNode* begin, int axis) : begin_(begin), axis_(axis) {}

    void sort(BoxNode* first, BoxNode* last) {
        split(first, last, static_cast<int>(last - first));
        if (last - first > kFew) {
            insert(first, first + kFew);
            for (BoxNode* at = first + kFew; at != last; ++at) sink(at);
        } else {
            insert(first, last);
        }
    }

 private:
    bool before(const BoxNode& a, const BoxNode& b) const { return middle(a, axis_) < middle(b, axis_); }   // @ 0x0020A6F0

    const BoxNode& middle_one(const BoxNode& a, const BoxNode& b, const BoxNode& c) const {
        if (before(a, b)) return before(b, c) ? b : before(a, c) ? c : a;
        return before(a, c) ? a : before(b, c) ? c : b;
    }

    // @ 0x001FF10C
    void split(BoxNode* first, BoxNode* last, int depth) {
        for (; last - first > kFew;) {
            if (depth == 0) return sort_by_heap(first, last);
            const BoxNode pivot = middle_one(*first, first[(last - first) / 2], last[-1]);
            BoxNode *low = first, *high = last;
            for (;; ++low) {
                while (before(*low, pivot)) ++low;
                do --high;
                while (before(pivot, *high));
                if (low >= high) break;
                std::swap(*low, *high);
            }
            depth /= 2;
            split(low, last, depth);
            last = low;
        }
    }

    void sort_by_heap(BoxNode* first, BoxNode* last) {
        const int count = static_cast<int>(last - first);
        for (int at = (count - 2) / 2; at >= 0; --at) settle(first, at, count, BoxNode(first[at]));
        while (last - first > 1) {
            const BoxNode value = *--last;
            *last = *first;
            settle(first, 0, static_cast<int>(last - first), value);
        }
    }
    // @ 0x0020C860
    void settle(BoxNode* first, int hole, int count, const BoxNode& value) {
        const int top = hole;
        int child = 2 * hole + 2;
        for (; child < count; child = 2 * child + 2) {
            if (before(first[child], first[child - 1])) --child;
            first[hole] = first[child];
            hole = child;
        }
        if (child == count) first[hole] = first[child - 1], hole = child - 1;
        for (int parent = (hole - 1) / 2; hole > top && before(first[parent], value); parent = (hole - 1) / 2) {
            first[hole] = first[parent];
            hole = parent;
        }
        first[hole] = value;
    }

    // @ 0x001FEEEC
    void insert(BoxNode* first, BoxNode* last) {
        if (first == last) return;
        for (BoxNode* at = first + 1; at != last; ++at) {
            if (!before(*at, *first)) {
                sink(at);
                continue;
            }
            const BoxNode value = *at;
            for (BoxNode* to = at; to != first; --to) *to = to[-1];
            *first = value;
        }
    }
    void sink(BoxNode* at) {
        const BoxNode value = *at;
        for (; at != begin_ && before(value, at[-1]); --at) *at = at[-1];   // FIX (A): with a NaN the original can go on before the list
        *at = value;
    }

    BoxNode* const begin_;
    const int axis_;
};

struct Middles {
    float of[2];
};

// @ 0x001F70E0
Middles mean_middle(const BoxNode* first, const BoxNode* last) {
    Middles sum{{0, 0}};
    for (const BoxNode* at = first; at != last; ++at)
        for (int axis = 0; axis < 2; ++axis) sum.of[axis] = canonical(sum.of[axis] + middle(*at, axis));
    const float count = static_cast<float>(last - first);
    return {{canonical(sum.of[0] / count), canonical(sum.of[1] / count)}};
}

// How far they are from the mean, squared, on average. @ 0x001F71C8
Middles spread(const BoxNode* first, const BoxNode* last, const Middles& mean) {
    Middles sum{{0, 0}};
    for (const BoxNode* at = first; at != last; ++at)
        for (int axis = 0; axis < 2; ++axis) {
            const float off = canonical(middle(*at, axis) - mean.of[axis]);
            sum.of[axis] = canonical(sum.of[axis] + canonical(off * off));
        }
    const float count = static_cast<float>(last - first);
    return {{canonical(sum.of[0] / count), canonical(sum.of[1] / count)}};
}

// @ 0x001E4D88
void add_to_tree(List<BoxNode>& things, uint32_t first, uint32_t last, List<BoxNode>& tree) {
    const uint32_t its = tree.size();
    tree.resize(its + 1);
    const uint32_t count = last - first;
    if (count < 2) {
        tree[its] = things[first];
        return;
    }
    Bounds2 bounds;                                               // 0x001F7040
    for (uint32_t i = first; i < last; ++i) bounds = around(bounds, things[i].m_bounds);
    tree[its].m_bounds = bounds;

    BoxNode *const begin = things.begin() + first, *const end = things.begin() + last;
    const Middles mean = mean_middle(begin, end), wide = spread(begin, end, mean);
    const int axis = wide.of[1] > wide.of[0] ? 1 : 0;
    // Those before the mean first.
    BoxNode *low = begin, *high = end;
    while (low != high) {
        if (middle(*low, axis) < mean.of[axis]) {
            ++low;
            continue;
        }
        do --high;
        while (low != high && crt::ge_or_nan(middle(*high, axis), mean.of[axis]));
        if (low != high) std::swap(*low++, *high);
    }
    uint32_t between = static_cast<uint32_t>(low - things.begin());
    if (between <= first + count / 3 || last - count / 3 - 1 <= between) {
        Sorter(things.begin(), axis).sort(begin, end);
        between = first + count / 2;
    }
    add_to_tree(things, first, between, tree);
    add_to_tree(things, between, last, tree);
    tree[its].m_next = tree.size();
}

}  // namespace

Bounds2 around(const Bounds2& a, const Bounds2& b) {
    return {{lesser(a.least.x, b.least.x), lesser(a.least.y, b.least.y)}, {greater(a.most.x, b.most.x), greater(a.most.y, b.most.y)}};
}
Bounds2 around(const Bounds2& a, const Vector2& point) { return around(a, Bounds2{point, point}); }

void build_tree(const List<const Bounds2*>& boxes, List<BoxNode>& tree) {
    tree.clear();
    if (boxes.empty()) return;
    tree.reserve(2 * boxes.size());
    List<BoxNode> things(boxes.size());
    for (const Bounds2* box : boxes) things.append({*box, BoxNode::kThing | things.size()});
    add_to_tree(things, 0, things.size(), tree);
}

}  // namespace msr::game
