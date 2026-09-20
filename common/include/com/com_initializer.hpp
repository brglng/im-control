#ifndef COM_INITIALIZER_HPP
#define COM_INITIALIZER_HPP

#include <windows.h>
#include "com_error.hpp"

// RAII owner for a thread's COM apartment: calls CoInitializeEx in the
// constructor and CoUninitialize in the destructor after every successful
// initialization (S_OK or S_FALSE).
class ComInitializer {
public:
    explicit ComInitializer(DWORD initFlags = COINIT_APARTMENTTHREADED) : mUninitialize(false) {
        HRESULT hr = CoInitializeEx(nullptr, initFlags);
        if (FAILED(hr)) {
            throw COMError(hr, "CoInitializeEx");
        }
        mUninitialize = SUCCEEDED(hr);
    }

    ComInitializer(const ComInitializer&) = delete;
    ComInitializer& operator=(const ComInitializer&) = delete;

    ComInitializer(ComInitializer&& other) noexcept : mUninitialize(other.mUninitialize) {
        other.mUninitialize = false;
    }

    ComInitializer& operator=(ComInitializer&& other) noexcept {
        if (this != &other) {
            if (mUninitialize) {
                CoUninitialize();
            }
            mUninitialize = other.mUninitialize;
            other.mUninitialize = false;
        }
        return *this;
    }

    ~ComInitializer() {
        if (mUninitialize) {
            CoUninitialize();
        }
    }

private:
    bool mUninitialize;
};

#endif /* end of include guard: COM_INITIALIZER_HPP */
