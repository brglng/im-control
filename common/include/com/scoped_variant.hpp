#ifndef COM_SCOPED_VARIANT_HPP
#define COM_SCOPED_VARIANT_HPP

#include <windows.h>
#include <oleauto.h>

// RAII owner for a VARIANT: initialized in the constructor and cleared in the destructor.
class ScopedVariant {
public:
    ScopedVariant() noexcept {
        VariantInit(&mVariant);
    }

    ScopedVariant(const ScopedVariant&) = delete;
    ScopedVariant& operator=(const ScopedVariant&) = delete;

    ScopedVariant(ScopedVariant&& other) noexcept : mVariant(other.mVariant) {
        VariantInit(&other.mVariant);
    }

    ScopedVariant& operator=(ScopedVariant&& other) noexcept {
        if (this != &other) {
            reset();
            mVariant = other.mVariant;
            VariantInit(&other.mVariant);
        }
        return *this;
    }

    ~ScopedVariant() {
        VariantClear(&mVariant);
    }

    void reset() noexcept {
        VariantClear(&mVariant);
        VariantInit(&mVariant);
    }

    VARIANT* get() noexcept {
        return &mVariant;
    }

    bool isInt() const noexcept {
        return mVariant.vt == VT_I4 || mVariant.vt == VT_UI4;
    }

    LONG asInt() const noexcept {
        return mVariant.lVal;
    }

    static ScopedVariant makeInt(LONG value) {
        ScopedVariant variant;
        variant.mVariant.vt = VT_I4;
        variant.mVariant.lVal = value;
        return variant;
    }

private:
    VARIANT mVariant;
};

#endif /* end of include guard: COM_SCOPED_VARIANT_HPP */
