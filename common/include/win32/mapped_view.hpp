#ifndef WIN32_MAPPED_VIEW_HPP
#define WIN32_MAPPED_VIEW_HPP

#include <windows.h>

// RAII owner for a view of a file mapping.
//
// UnmapViewOfFile is called in the destructor. The view must outlive every
// pointer obtained from as(): unmapping invalidates them.
class MappedView {
public:
    MappedView() noexcept : mData(nullptr), mSize(0) {}
    MappedView(void* data, SIZE_T size) noexcept : mData(data), mSize(size) {}

    MappedView(const MappedView&) = delete;
    MappedView& operator=(const MappedView&) = delete;

    MappedView(MappedView&& other) noexcept : mData(other.mData), mSize(other.mSize) {
        other.mData = nullptr;
        other.mSize = 0;
    }

    MappedView& operator=(MappedView&& other) noexcept {
        if (this != &other) {
            reset();
            mData = other.mData;
            mSize = other.mSize;
            other.mData = nullptr;
            other.mSize = 0;
        }
        return *this;
    }

    ~MappedView() {
        reset();
    }

    void reset() noexcept {
        if (mData) {
            UnmapViewOfFile(mData);
        }
        mData = nullptr;
        mSize = 0;
    }

    void* data() const noexcept {
        return mData;
    }

    SIZE_T size() const noexcept {
        return mSize;
    }

    bool valid() const noexcept {
        return mData != nullptr;
    }

    explicit operator bool() const noexcept {
        return valid();
    }

    template <typename T>
    T* as() const noexcept {
        return static_cast<T*>(mData);
    }

private:
    void* mData;
    SIZE_T mSize;
};

#endif /* end of include guard: WIN32_MAPPED_VIEW_HPP */
