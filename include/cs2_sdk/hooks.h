#pragma once

#include <khook.hpp>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>
#include "platform.h"

namespace cs2_sdk::hooks {

// KHook's Virtual::Add has no return value. Check the registered vtable slot instead.
template <typename CLASS, typename RETURN, typename... ARGS> class CheckedVirtual : public KHook::Virtual<CLASS, RETURN, ARGS...>
{
    using Base = KHook::Virtual<CLASS, RETURN, ARGS...>;

  public:
    using Base::Base;

    bool AddChecked(CLASS* object)
    {
        if (!object || !KHook::__exported__khook || this->_vtbl_index < 0) return false;
        void** address = *reinterpret_cast<void***>(object) + this->_vtbl_index;
        Base::Add(object);
        std::lock_guard guard(this->_hooks_stored);
        return this->_addr_hook_ids.contains(address);
    }

    // Call outside active callbacks. Keep registered contexts for later reattachment.
    bool RemoveAll()
    {
        if (!KHook::__exported__khook) return false;
        std::vector<std::pair<KHook::HookID_t, void*>> hooks;
        {
            std::lock_guard guard(this->_hooks_stored);
            hooks.reserve(this->_hook_ids_addr.size());
            for (const auto& [id, address] : this->_hook_ids_addr)
                hooks.emplace_back(id, address);
        }

        // Never hold the registration mutex while waiting for callbacks to finish.
        for (const auto& [id, address] : hooks)
        {
            KHook::RemoveHook(id, false);
            std::lock_guard guard(this->_hooks_stored);
            this->_hook_ids_addr.erase(id);
            this->_addr_hook_ids.erase(address);
        }
        this->ClearHooks();
        return true;
    }
};

// Owns a typed KHook registration with synchronous teardown.
template <typename RETURN, typename... ARGS> class NativeHook
{
    class CheckedFunction : public KHook::Function<RETURN, ARGS...>
    {
      public:
        using KHook::Function<RETURN, ARGS...>::Function;
        // Checks whether KHook accepted the registration.
        bool Registered() const { return this->_associated_hook_id != KHook::INVALID_HOOK; }
    };
    std::unique_ptr<CheckedFunction> m_hook;

  public:
    using Callback = KHook::Return<RETURN> (*)(ARGS...);

    // Registers a function with the shared KHook engine.
    bool Install(void* target, Callback pre, Callback post = nullptr)
    {
        if (m_hook || !target || !KHook::__exported__khook) return false;
        m_hook = std::make_unique<CheckedFunction>(pre, post);
        m_hook->Configure(target);
        if (m_hook->Registered()) return true;
        m_hook.reset();
        return false;
    }

    // Waits for active invocations before releasing callback storage.
    void Remove() { m_hook.reset(); }
    // Reports an active registration.
    bool Active() const { return m_hook != nullptr; }
    // Calls raw engine code; callbacks forward through KHook actions.
    RETURN CallOriginal(ARGS... args) { return m_hook->CallOriginal(args...); }
};

// Keep preparation separate from registration when callbacks depend on one another.
template <typename Function> class StagedHook;

template <typename R, typename... Args> class StagedHook<R (*)(Args...)>
{
    using Hook = NativeHook<R, Args...>;
    using Function = R (*)(Args...);
    void* m_target = nullptr;
    typename Hook::Callback m_callback = nullptr;
    Hook m_hook;

  public:
    bool Prepare(void* target, typename Hook::Callback callback)
    {
        if (m_target || !target || !callback) return false;
        m_target = target;
        m_callback = callback;
        return true;
    }

    bool Enable() { return m_hook.Install(m_target, m_callback); }
    bool Active() const { return m_hook.Active(); }

    // Continue the callback chain, not the raw original function.
    KHook::Return<R> Continue(Args... args) const
    {
        return KHook::Recall(reinterpret_cast<Function>(m_target), KHook::Return<R>{ KHook::Action::Ignore }, std::forward<Args>(args)...);
    }

    void Remove()
    {
        m_hook.Remove();
        m_target = nullptr;
        m_callback = nullptr;
    }
};

} // namespace cs2_sdk::hooks
