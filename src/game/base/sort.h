// The sort of the original's C++ library, which leaves equal things in an order of its own: what isn't told apart by `before`
// must end up as it does there. docs/lists.md, "Sorting".
#pragma once
#include <cstdint>
#include <utility>

namespace msr {

namespace sorting {

constexpr int32_t kFew = 16;

// Puts a value in the heap below `hole`, whose place is free, then lifts it as far as `top`.
template <class T, class Before>
void sink(T* first, int32_t hole, int32_t count, T value, Before before) {
    const int32_t top = hole;
    int32_t child = 2 * hole + 2;
    for (; child < count; child = 2 * child + 2) {
        if (before(first[child], first[child - 1])) --child;
        first[hole] = first[child];
        hole = child;
    }
    if (child == count) {
        first[hole] = first[child - 1];
        hole = child - 1;
    }
    for (int32_t parent = (hole - 1) / 2; hole > top && before(first[parent], value); parent = (hole - 1) / 2) {
        first[hole] = first[parent];
        hole = parent;
    }
    first[hole] = value;
}

template <class T, class Before>
void heap_sort(T* first, T* last, Before before) {
    int32_t count = int32_t(last - first);
    for (int32_t i = (count - 2) / 2; count >= 2 && i >= 0; --i) sink(first, i, count, first[i], before);
    while (count > 1) {
        --count;
        const T value = first[count];
        first[count] = first[0];
        sink(first, 0, count, value, before);
    }
}

// The one of three that belongs between the others.
template <class T, class Before>
const T& middle(const T& a, const T& b, const T& c, Before before) {
    if (before(a, b)) return before(b, c) ? b : before(a, c) ? c : a;
    return before(a, c) ? a : before(b, c) ? c : b;
}

// Sorts until only runs of a few are left unsorted. `depth`: how often it may divide before it turns to the heap.
template <class T, class Before>
void divide(T* first, T* last, int32_t depth, Before before) {   // @ 0x0015B46C
    while (last - first > kFew) {
        if (depth == 0) return heap_sort(first, last, before);
        const T pivot = middle(first[0], first[(last - first) / 2], last[-1], before);
        T* low = first;
        T* high = last;
        for (;; ++low) {
            while (before(*low, pivot)) ++low;
            do --high;
            while (before(pivot, *high));
            if (low >= high) break;
            std::swap(*low, *high);
        }
        depth /= 2;
        divide(low, last, depth, before);
        last = low;
    }
}

// Moves a value down to its place; something before it must stop it.
template <class T, class Before>
void slide_down(T* at, Before before) {
    const T value = *at;
    for (; before(value, at[-1]); --at) *at = at[-1];
    *at = value;
}

template <class T, class Before>
void insert_each(T* first, T* last, Before before) {             // @ 0x0015B37C
    if (first == last) return;
    for (T* at = first + 1; at != last; ++at) {
        if (!before(*at, *first)) {
            slide_down(at, before);
            continue;
        }
        const T value = *at;
        for (T* to = at; to != first; --to) *to = to[-1];
        *first = value;
    }
}

}  // namespace sorting

template <class T, class Before>
void sort(T* first, T* last, Before before) {                    // inline at 0x0013A278
    if (first == last) return;
    sorting::divide(first, last, int32_t(last - first), before);
    if (last - first <= sorting::kFew) return sorting::insert_each(first, last, before);
    sorting::insert_each(first, first + sorting::kFew, before);
    for (T* at = first + sorting::kFew; at != last; ++at) sorting::slide_down(at, before);
}

}  // namespace msr
