#ifndef WIN32_FILE_MAPPING_HPP
#define WIN32_FILE_MAPPING_HPP

#include <utility>
#include <windows.h>
#include "win32/handle.hpp"
#include "win32/mapped_view.hpp"
#include "winapi_error.hpp"

// RAII owner for a file mapping object.
class FileMapping {
public:
    FileMapping() noexcept = default;

    FileMapping(const FileMapping&) = delete;
    FileMapping& operator=(const FileMapping&) = delete;

    FileMapping(FileMapping&&) noexcept = default;
    FileMapping& operator=(FileMapping&&) noexcept = default;

    // Creates a page-file backed mapping of the given size under the given
    // name. Throws WinAPIError when CreateFileMappingA fails.
    static FileMapping create(const char* name, SIZE_T size) {
        // The size is carried as two DWORDs; going through a 64-bit value keeps
        // the high part correct on 64-bit Windows without shifting a 32-bit
        // SIZE_T by 32.
        const unsigned long long size64 = static_cast<unsigned long long>(size);
        Handle acquired(CreateFileMappingA(INVALID_HANDLE_VALUE,
                                           nullptr,
                                           PAGE_READWRITE,
                                           static_cast<DWORD>(size64 >> 32),
                                           static_cast<DWORD>(size64 & 0xFFFFFFFFull),
                                           name));
        if (!acquired) {
            throw WinAPIError(GetLastError(), "CreateFileMappingA");
        }
        return FileMapping(std::move(acquired));
    }

    // Opens an existing named mapping.
    // Throws WinAPIError when OpenFileMappingA fails.
    static FileMapping open(const char* name, DWORD access) {
        Handle acquired(OpenFileMappingA(access, FALSE, name));
        if (!acquired) {
            throw WinAPIError(GetLastError(), "OpenFileMappingA");
        }
        return FileMapping(std::move(acquired));
    }

    // Maps a view of the whole mapping into the calling process.
    // Throws WinAPIError when MapViewOfFile fails.
    MappedView map(DWORD access, SIZE_T size) const {
        void* data = MapViewOfFile(mHandle.get(), access, 0, 0, size);
        MappedView acquired(data, data ? size : 0);
        if (!data) {
            throw WinAPIError(GetLastError(), "MapViewOfFile");
        }
        return acquired;
    }

    // Releases the mapping handle.
    void reset() noexcept {
        mHandle.reset();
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
    explicit FileMapping(Handle&& handle) noexcept : mHandle(std::move(handle)) {}

    Handle mHandle;
};

#endif /* end of include guard: WIN32_FILE_MAPPING_HPP */
