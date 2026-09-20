#ifndef WIN32_MODULE_HPP
#define WIN32_MODULE_HPP

#include <windows.h>
#include "winapi_error.hpp"

// RAII owner for a loaded module.
//
// FreeLibrary is called in the destructor, but only for modules this wrapper
// loaded itself: a module that was already present in the process is used and
// left alone, so the wrapper never unloads something it does not own.
class Module {
public:
    Module() noexcept : mModule(nullptr), mOwnsModule(false) {}

    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    Module(Module&& other) noexcept : mModule(other.mModule), mOwnsModule(other.mOwnsModule) {
        other.mModule = nullptr;
        other.mOwnsModule = false;
    }

    Module& operator=(Module&& other) noexcept {
        if (this != &other) {
            reset();
            mModule = other.mModule;
            mOwnsModule = other.mOwnsModule;
            other.mModule = nullptr;
            other.mOwnsModule = false;
        }
        return *this;
    }

    ~Module() {
        reset();
    }

    // Unloads the module when this wrapper owns it.
    void reset() noexcept {
        if (mOwnsModule && mModule) {
            FreeLibrary(mModule);
        }
        mModule = nullptr;
        mOwnsModule = false;
    }

    // Loads a module. Throws WinAPIError when LoadLibraryA fails.
    static Module load(const char* path) {
        Module acquired(LoadLibraryA(path), true);
        if (!acquired) {
            throw WinAPIError(GetLastError(), "LoadLibraryA");
        }
        return acquired;
    }

    // Loads a module. Throws WinAPIError when LoadLibraryW fails.
    static Module load(const wchar_t* path) {
        Module acquired(LoadLibraryW(path), true);
        if (!acquired) {
            throw WinAPIError(GetLastError(), "LoadLibraryW");
        }
        return acquired;
    }

    // Returns the module if it is already loaded, otherwise loads it and
    // takes ownership. Throws WinAPIError when it has to be loaded and
    // LoadLibraryW fails.
    static Module acquire(const wchar_t* name) {
        HMODULE module = GetModuleHandleW(name);
        if (module) {
            return Module(module, false);
        }
        Module acquired(LoadLibraryW(name), true);
        if (!acquired) {
            throw WinAPIError(GetLastError(), "LoadLibraryW");
        }
        return acquired;
    }

    // Resolves an exported symbol. Throws WinAPIError when the module has no
    // such export.
    template <typename Fn>
    Fn getProcAddress(const char* name) const {
        Fn fn = reinterpret_cast<Fn>(GetProcAddress(mModule, name));
        if (!fn) {
            throw WinAPIError(GetLastError(), "GetProcAddress");
        }
        return fn;
    }

    HMODULE get() const noexcept {
        return mModule;
    }

    bool valid() const noexcept {
        return mModule != nullptr;
    }

    explicit operator bool() const noexcept {
        return valid();
    }

private:
    Module(HMODULE module, bool ownsModule) noexcept : mModule(module), mOwnsModule(ownsModule) {}

    HMODULE mModule;
    bool mOwnsModule;
};

#endif /* end of include guard: WIN32_MODULE_HPP */
