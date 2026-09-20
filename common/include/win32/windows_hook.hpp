#ifndef WIN32_WINDOWS_HOOK_HPP
#define WIN32_WINDOWS_HOOK_HPP

#include <windows.h>
#include "winapi_error.hpp"

// RAII owner for a hook installed with SetWindowsHookEx.
//
// The hook is removed with UnhookWindowsHookEx in the destructor. The module
// providing the hook procedure must stay loaded for at least as long as the
// hook exists, which is the caller's responsibility.
class WindowsHook {
public:
    WindowsHook() noexcept : mHook(nullptr) {}

    WindowsHook(const WindowsHook&) = delete;
    WindowsHook& operator=(const WindowsHook&) = delete;

    WindowsHook(WindowsHook&& other) noexcept : mHook(other.mHook) {
        other.mHook = nullptr;
    }

    WindowsHook& operator=(WindowsHook&& other) noexcept {
        if (this != &other) {
            reset();
            mHook = other.mHook;
            other.mHook = nullptr;
        }
        return *this;
    }

    ~WindowsHook() {
        reset();
    }

    // Installs a hook. Throws WinAPIError when SetWindowsHookExA fails.
    static WindowsHook install(int hookId, HOOKPROC proc, HMODULE module, DWORD threadId) {
        WindowsHook acquired(SetWindowsHookExA(hookId, proc, module, threadId));
        if (!acquired) {
            throw WinAPIError(GetLastError(), "SetWindowsHookExA");
        }
        return acquired;
    }

    // Removes the hook.
    void reset() noexcept {
        if (mHook) {
            UnhookWindowsHookEx(mHook);
        }
        mHook = nullptr;
    }

    HHOOK get() const noexcept {
        return mHook;
    }

    bool valid() const noexcept {
        return mHook != nullptr;
    }

    explicit operator bool() const noexcept {
        return valid();
    }

private:
    explicit WindowsHook(HHOOK hook) noexcept : mHook(hook) {}

    HHOOK mHook;
};

#endif /* end of include guard: WIN32_WINDOWS_HOOK_HPP */
