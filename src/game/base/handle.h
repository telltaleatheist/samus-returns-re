// A pointer that is null once what it points to is gone.
#pragma once
#include <memory>

namespace msr {

// What a thing shares with its handles, once it has any. It is a member of the thing, and goes with it.
template <class T>
class HandleLink {
 public:
    HandleLink() = default;
    HandleLink(const HandleLink&) = delete;
    HandleLink& operator=(const HandleLink&) = delete;
    ~HandleLink() { let_go(); }

    // From now on every handle is null, though the thing may still be there.
    void let_go() {
        if (m_shared) *m_shared = nullptr;
    }
    // The same, but handles that are made after it aren't: the thing is used anew.
    void renew() {
        let_go();
        m_shared.reset();
    }

 private:
    template <class> friend class Handle;
    std::shared_ptr<T*> m_shared;                        // the thing; the original counts its handles there too
};

// To anything with a HandleLink of its own named m_link.
template <class T>
class Handle {
 public:
    static constexpr uint32_t k3dsSize = 4;
    Handle() = default;
    Handle(T* to) : Handle(to, to ? &to->m_link : nullptr) {}
    T* get() const { return m_shared ? *m_shared : nullptr; }
    T* operator->() const { return get(); }
    explicit operator bool() const { return get() != nullptr; }

 protected:
    Handle(T* to, HandleLink<T>* link) {
        if (!to) return;
        if (!link->m_shared) link->m_shared = std::make_shared<T*>(to);
        m_shared = link->m_shared;
    }

 private:
    // +0x00 not kept, 4 bytes: what the thing shares with its handles: m_shared
    std::shared_ptr<T*> m_shared;   // ours alone: that
};

}  // namespace msr
