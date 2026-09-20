#ifndef WIN32_REGISTRY_KEY_HPP
#define WIN32_REGISTRY_KEY_HPP

#include <string>
#include <windows.h>
#include "winapi_error.hpp"

// RAII owner for an open registry key.
//
// RegCloseKey is called in the destructor. Registry functions report failures
// through their return value rather than GetLastError(), so the codes carried
// by the thrown WinAPIError come from those return values.
class RegistryKey {
public:
    RegistryKey() noexcept : mKey(nullptr) {}

    RegistryKey(const RegistryKey&) = delete;
    RegistryKey& operator=(const RegistryKey&) = delete;

    RegistryKey(RegistryKey&& other) noexcept : mKey(other.mKey) {
        other.mKey = nullptr;
    }

    RegistryKey& operator=(RegistryKey&& other) noexcept {
        if (this != &other) {
            reset();
            mKey = other.mKey;
            other.mKey = nullptr;
        }
        return *this;
    }

    ~RegistryKey() {
        reset();
    }

    // Opens a subkey. Throws WinAPIError when RegOpenKeyExA fails, which
    // includes the case where the key does not exist.
    static RegistryKey open(HKEY root, const char* subKey, REGSAM access) {
        HKEY key = nullptr;
        LONG result = RegOpenKeyExA(root, subKey, 0, access, &key);
        RegistryKey acquired(key);
        if (result != ERROR_SUCCESS) {
            throw WinAPIError(static_cast<DWORD>(result), "RegOpenKeyExA");
        }
        return acquired;
    }

    // Reads a REG_SZ value. Throws WinAPIError when the value does not exist,
    // holds another type, or its data cannot be read.
    std::string queryString(const char* valueName) const {
        char buffer[256] = {0};
        DWORD size = sizeof(buffer);
        DWORD type = 0;
        LONG result = RegQueryValueExA(mKey,
                                       valueName,
                                       nullptr,
                                       &type,
                                       reinterpret_cast<LPBYTE>(buffer),
                                       &size);
        if (result != ERROR_SUCCESS) {
            throw WinAPIError(static_cast<DWORD>(result), "RegQueryValueExA");
        }
        if (type != REG_SZ) {
            throw WinAPIError(ERROR_INVALID_DATA, "RegQueryValueExA");
        }
        // RegQueryValueExA does not guarantee NUL termination when the stored
        // data fills the whole buffer.
        buffer[sizeof(buffer) - 1] = '\0';
        return std::string(buffer);
    }

    // Closes the key.
    void reset() noexcept {
        if (mKey) {
            RegCloseKey(mKey);
        }
        mKey = nullptr;
    }

    HKEY get() const noexcept {
        return mKey;
    }

    bool valid() const noexcept {
        return mKey != nullptr;
    }

    explicit operator bool() const noexcept {
        return valid();
    }

private:
    explicit RegistryKey(HKEY key) noexcept : mKey(key) {}

    HKEY mKey;
};

#endif /* end of include guard: WIN32_REGISTRY_KEY_HPP */
