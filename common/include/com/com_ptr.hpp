#ifndef COM_PTR_HPP
#define COM_PTR_HPP

#include <unknwn.h>

// Minimal owning smart pointer for a COM interface.
// Releases the interface in the destructor; non-copyable and movable.
template <typename T>
class ComPtr {
public:
    ComPtr() noexcept : mPtr(nullptr) {}
    explicit ComPtr(T* ptr) noexcept : mPtr(ptr) {}

    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;

    ComPtr(ComPtr&& other) noexcept : mPtr(other.mPtr) {
        other.mPtr = nullptr;
    }

    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            reset(other.mPtr);
            other.mPtr = nullptr;
        }
        return *this;
    }

    ~ComPtr() {
        reset();
    }

    void reset(T* ptr = nullptr) noexcept {
        if (mPtr) {
            mPtr->Release();
        }
        mPtr = ptr;
    }

    T* get() const noexcept {
        return mPtr;
    }

    T* release() noexcept {
        T* ptr = mPtr;
        mPtr = nullptr;
        return ptr;
    }

    T* operator->() const noexcept {
        return mPtr;
    }

    explicit operator bool() const noexcept {
        return mPtr != nullptr;
    }

private:
    T* mPtr;
};

#endif /* end of include guard: COM_PTR_HPP */
