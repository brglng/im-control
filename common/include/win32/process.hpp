#ifndef WIN32_PROCESS_HPP
#define WIN32_PROCESS_HPP

#include <utility>
#include <windows.h>
#include "win32/handle.hpp"
#include "winapi_error.hpp"

// RAII owner for a process, optionally with the main thread of that process.
//
// Both handles are closed in the destructor.
class Process {
public:
    Process() noexcept = default;

    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    Process(Process&&) noexcept = default;
    Process& operator=(Process&&) noexcept = default;

    // Opens an existing process. Throws WinAPIError when OpenProcess fails.
    static Process open(DWORD processId, DWORD access) {
        Handle process(OpenProcess(access, FALSE, processId));
        if (!process) {
            throw WinAPIError(GetLastError(), "OpenProcess");
        }
        return Process(std::move(process), Handle());
    }

    // Starts a process. Throws WinAPIError when CreateProcessA fails.
    static Process spawn(const char* applicationName) {
        STARTUPINFOA si = {};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi = {};
        if (!CreateProcessA(applicationName,
                            nullptr,
                            nullptr,
                            nullptr,
                            FALSE,
                            0,
                            nullptr,
                            nullptr,
                            &si,
                            &pi)) {
            throw WinAPIError(GetLastError(), "CreateProcessA");
        }
        return Process(Handle(pi.hProcess), Handle(pi.hThread));
    }

    // Closes both handles.
    void reset() noexcept {
        mProcess.reset();
        mThread.reset();
    }

    // Waits for the process to exit; see Handle::wait.
    WaitResult wait(DWORD timeoutMs) const noexcept {
        return mProcess.wait(timeoutMs);
    }

    HANDLE processHandle() const noexcept {
        return mProcess.get();
    }

    HANDLE threadHandle() const noexcept {
        return mThread.get();
    }

    bool valid() const noexcept {
        return mProcess.valid();
    }

    explicit operator bool() const noexcept {
        return valid();
    }

private:
    Process(Handle&& process, Handle&& thread) noexcept
        : mProcess(std::move(process)),
          mThread(std::move(thread)) {}

    Handle mProcess;
    Handle mThread;
};

#endif /* end of include guard: WIN32_PROCESS_HPP */
