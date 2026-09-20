#ifndef WIN32_FILE_HPP
#define WIN32_FILE_HPP

#include <cstdio>
#include <windows.h>
#include "winapi_error.hpp"

// RAII owner for a C runtime stream opened with fopen.
//
// fclose is called in the destructor. The standard streams are not owned by
// this wrapper: only files returned by open() are closed.
class File {
public:
    File() noexcept : mFile(nullptr) {}

    File(const File&) = delete;
    File& operator=(const File&) = delete;

    File(File&& other) noexcept : mFile(other.mFile) {
        other.mFile = nullptr;
    }

    File& operator=(File&& other) noexcept {
        if (this != &other) {
            reset();
            mFile = other.mFile;
            other.mFile = nullptr;
        }
        return *this;
    }

    ~File() {
        reset();
    }

    // Opens a file. Throws WinAPIError when fopen fails. fopen reports
    // failures through errno; GetLastError() is reported instead so that the
    // diagnostic value this code has always logged is preserved.
    static File open(const char* path, const char* mode) {
        File acquired(std::fopen(path, mode));
        if (!acquired) {
            throw WinAPIError(GetLastError(), "fopen");
        }
        return acquired;
    }

    // Closes the file.
    void reset() noexcept {
        if (mFile) {
            std::fclose(mFile);
        }
        mFile = nullptr;
    }

    FILE* get() const noexcept {
        return mFile;
    }

    FILE* release() noexcept {
        FILE* file = mFile;
        mFile = nullptr;
        return file;
    }

    bool valid() const noexcept {
        return mFile != nullptr;
    }

    explicit operator bool() const noexcept {
        return valid();
    }

private:
    explicit File(FILE* file) noexcept : mFile(file) {}

    FILE* mFile;
};

#endif /* end of include guard: WIN32_FILE_HPP */
