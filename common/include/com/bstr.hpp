#ifndef COM_BSTR_HPP
#define COM_BSTR_HPP

#include <oleauto.h>

// RAII owner for a BSTR returned by a COM API.
// Frees the string with SysFreeString in the destructor.
class Bstr {
public:
    Bstr() noexcept : mBstr(nullptr) {}
    explicit Bstr(BSTR bstr) noexcept : mBstr(bstr) {}

    Bstr(const Bstr&) = delete;
    Bstr& operator=(const Bstr&) = delete;

    Bstr(Bstr&& other) noexcept : mBstr(other.mBstr) {
        other.mBstr = nullptr;
    }

    Bstr& operator=(Bstr&& other) noexcept {
        if (this != &other) {
            reset(other.mBstr);
            other.mBstr = nullptr;
        }
        return *this;
    }

    ~Bstr() {
        reset();
    }

    void reset(BSTR bstr = nullptr) noexcept {
        if (mBstr) {
            SysFreeString(mBstr);
        }
        mBstr = bstr;
    }

    BSTR get() const noexcept {
        return mBstr;
    }

    const wchar_t* c_str() const noexcept {
        return mBstr;
    }

    explicit operator bool() const noexcept {
        return mBstr != nullptr;
    }

private:
    BSTR mBstr;
};

#endif /* end of include guard: COM_BSTR_HPP */
