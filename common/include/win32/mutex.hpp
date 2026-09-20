#ifndef WIN32_MUTEX_HPP
#define WIN32_MUTEX_HPP

#include <utility>
#include <windows.h>
#include "win32/handle.hpp"
#include "winapi_error.hpp"

// RAII owner for a mutex object.
//
// The mutex is released by the kernel when the process exits, so an abandoned
// mutex only has to be handled by whoever waits on it.
class Mutex {
public:
    Mutex() noexcept = default;

    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;

    Mutex(Mutex&&) noexcept = default;
    Mutex& operator=(Mutex&&) noexcept = default;

    // Creates a named or unnamed mutex.
    // Throws WinAPIError when CreateMutexA fails.
    static Mutex create(const char* name) {
        Handle acquired(CreateMutexA(nullptr, FALSE, name));
        if (!acquired) {
            throw WinAPIError(GetLastError(), "CreateMutexA");
        }
        return Mutex(std::move(acquired));
    }

    // Releases ownership of the mutex. Throws WinAPIError when ReleaseMutex
    // fails, which happens when the calling thread does not own the mutex.
    void release() const {
        if (!ReleaseMutex(mHandle.get())) {
            throw WinAPIError(GetLastError(), "ReleaseMutex");
        }
    }

    // Waits until the mutex can be acquired; see Handle::wait.
    WaitResult wait(DWORD timeoutMs) const noexcept {
        return mHandle.wait(timeoutMs);
    }

    HANDLE get() const noexcept {
        return mHandle.get();
    }

    bool valid() const noexcept {
        return mHandle.valid();
    }

    explicit operator bool() const noexcept {
        return mHandle.valid();
    }

private:
    explicit Mutex(Handle&& handle) noexcept : mHandle(std::move(handle)) {}

    Handle mHandle;
};

#endif /* end of include guard: WIN32_MUTEX_HPP */
