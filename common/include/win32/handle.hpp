#ifndef WIN32_HANDLE_HPP
#define WIN32_HANDLE_HPP

#include <windows.h>

// Outcome of waiting for a kernel object to become signaled.
enum class WaitResult {
    Signaled,
    Abandoned,
    Timeout,
    Failed,
};

// RAII owner for a kernel object handle.
//
// CloseHandle is called in the destructor. Both NULL and INVALID_HANDLE_VALUE
// are treated as "no handle", so a failed API call can be adopted and then
// reported without leaking.
class Handle {
public:
    Handle() noexcept : mHandle(nullptr) {}
    explicit Handle(HANDLE handle) noexcept : mHandle(handle) {}

    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    Handle(Handle&& other) noexcept : mHandle(other.mHandle) {
        other.mHandle = nullptr;
    }

    Handle& operator=(Handle&& other) noexcept {
        if (this != &other) {
            reset(other.mHandle);
            other.mHandle = nullptr;
        }
        return *this;
    }

    ~Handle() {
        reset();
    }

    void reset(HANDLE handle = nullptr) noexcept {
        if (isValid(mHandle)) {
            CloseHandle(mHandle);
        }
        mHandle = handle;
    }

    HANDLE release() noexcept {
        HANDLE handle = mHandle;
        mHandle = nullptr;
        return handle;
    }

    HANDLE get() const noexcept {
        return mHandle;
    }

    bool valid() const noexcept {
        return isValid(mHandle);
    }

    explicit operator bool() const noexcept {
        return valid();
    }

    // Waits for the object to become signaled. This never throws, because
    // waiting is an ordinary operation with several outcomes: the caller
    // inspects the result and reads GetLastError() when it is
    // WaitResult::Failed. No other API is called before returning, so that
    // error code is still available to the caller.
    WaitResult wait(DWORD timeoutMs) const noexcept {
        switch (WaitForSingleObject(mHandle, timeoutMs)) {
            case WAIT_OBJECT_0:
                return WaitResult::Signaled;
            case WAIT_ABANDONED:
                return WaitResult::Abandoned;
            case WAIT_TIMEOUT:
                return WaitResult::Timeout;
            default:
                return WaitResult::Failed;
        }
    }

private:
    static bool isValid(HANDLE handle) noexcept {
        return handle != nullptr && handle != INVALID_HANDLE_VALUE;
    }

    HANDLE mHandle;
};

#endif /* end of include guard: WIN32_HANDLE_HPP */
