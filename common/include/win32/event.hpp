#ifndef WIN32_EVENT_HPP
#define WIN32_EVENT_HPP

#include <utility>
#include <windows.h>
#include "win32/handle.hpp"
#include "winapi_error.hpp"

// RAII owner for an event object.
//
// create() and open() throw WinAPIError when the object cannot be obtained.
// clear() clears the signaled state, matching ResetEvent; reset() releases the
// handle, which is what reset() means in every other wrapper here.
class Event {
public:
    Event() noexcept = default;

    Event(const Event&) = delete;
    Event& operator=(const Event&) = delete;

    Event(Event&&) noexcept = default;
    Event& operator=(Event&&) noexcept = default;

    // Creates a named or unnamed event.
    // Throws WinAPIError when CreateEventA fails.
    static Event create(const char* name, bool manualReset, bool initialState) {
        Handle acquired(CreateEventA(nullptr, manualReset ? TRUE : FALSE, initialState ? TRUE : FALSE, name));
        if (!acquired) {
            throw WinAPIError(GetLastError(), "CreateEventA");
        }
        return Event(std::move(acquired));
    }

    // Opens an existing named event.
    // Throws WinAPIError when OpenEventA fails.
    static Event open(const char* name, DWORD access) {
        Handle acquired(OpenEventA(access, FALSE, name));
        if (!acquired) {
            throw WinAPIError(GetLastError(), "OpenEventA");
        }
        return Event(std::move(acquired));
    }

    // Signals the event. Throws WinAPIError when SetEvent fails.
    void set() const {
        if (!SetEvent(mHandle.get())) {
            throw WinAPIError(GetLastError(), "SetEvent");
        }
    }

    // Clears the signaled state. Throws WinAPIError when ResetEvent fails.
    // This is named clear() rather than reset() so that reset() keeps its
    // usual meaning across these wrappers: releasing the owned resource.
    void clear() const {
        if (!ResetEvent(mHandle.get())) {
            throw WinAPIError(GetLastError(), "ResetEvent");
        }
    }

    // Releases the event handle.
    void reset() noexcept {
        mHandle.reset();
    }

    // Waits for the event to become signaled; see Handle::wait.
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
    explicit Event(Handle&& handle) noexcept : mHandle(std::move(handle)) {}

    Handle mHandle;
};

#endif /* end of include guard: WIN32_EVENT_HPP */
