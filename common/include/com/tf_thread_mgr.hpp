#ifndef COM_TF_THREAD_MGR_HPP
#define COM_TF_THREAD_MGR_HPP

#include <utility>
#include <windows.h>
#include <msctf.h>
#include "com/com_ptr.hpp"
#include "com/tf_compartment_mgr.hpp"
#include "com_error.hpp"
#include "winapi_error.hpp"

// Thin wrapper around ITfThreadMgr.
//
// TF_GetThreadMgr is exported by msctf.dll as a per-thread ThreadMgr singleton.
// On Windows 11, CoCreateInstance(CLSID_TF_ThreadMgr) returns a NEW instance
// instead of the per-thread singleton, so compartment writes don't trigger
// OnChange notifications on sinks registered on the framework-provided instance.
// TF_GetThreadMgr reliably returns the per-thread singleton on both Win10/Win11.
class TfThreadMgr {
public:
    // Returns the per-thread ThreadMgr singleton by looking up TF_GetThreadMgr
    // in msctf.dll dynamically. Throws WinAPIError when the module or the
    // export cannot be loaded, and COMError when TF_GetThreadMgr fails.
    static TfThreadMgr getThreadMgrSingleton() {
        HMODULE module = GetModuleHandleW(L"msctf.dll");
        bool ownsModule = false;
        if (!module) {
            module = LoadLibraryW(L"msctf.dll");
            if (!module) {
                throw WinAPIError(GetLastError(), "LoadLibraryW(msctf.dll)");
            }
            ownsModule = true;
        }

        try {
            auto getThreadMgr = reinterpret_cast<PFN_TF_GetThreadMgr>(GetProcAddress(module, "TF_GetThreadMgr"));
            if (!getThreadMgr) {
                throw WinAPIError(GetLastError(), "GetProcAddress(msctf.dll, TF_GetThreadMgr)");
            }
            ITfThreadMgr* threadMgr = nullptr;
            HRESULT hr = getThreadMgr(&threadMgr);
            ComPtr<ITfThreadMgr> acquiredThreadMgr(threadMgr);
            if (FAILED(hr)) {
                throw COMError(hr, "TF_GetThreadMgr");
            }
            if (!acquiredThreadMgr) {
                throw COMError(E_POINTER, "TF_GetThreadMgr");
            }
            return TfThreadMgr(acquiredThreadMgr.release(), module, ownsModule);
        } catch (...) {
            if (ownsModule) {
                FreeLibrary(module);
            }
            throw;
        }
    }

    TfThreadMgr(const TfThreadMgr&) = delete;
    TfThreadMgr& operator=(const TfThreadMgr&) = delete;

    TfThreadMgr(TfThreadMgr&& other) noexcept
        : mThreadMgr(std::move(other.mThreadMgr)),
          mModule(other.mModule),
          mOwnsModule(other.mOwnsModule),
          mClientId(other.mClientId) {
        other.mModule = nullptr;
        other.mOwnsModule = false;
        other.mClientId = TF_CLIENTID_NULL;
    }

    TfThreadMgr& operator=(TfThreadMgr&& other) noexcept {
        if (this != &other) {
            release();
            mThreadMgr = std::move(other.mThreadMgr);
            mModule = other.mModule;
            mOwnsModule = other.mOwnsModule;
            mClientId = other.mClientId;
            other.mModule = nullptr;
            other.mOwnsModule = false;
            other.mClientId = TF_CLIENTID_NULL;
        }
        return *this;
    }

    ~TfThreadMgr() {
        release();
    }

    // Activates the thread manager for this client and returns the client ID.
    // The manager is deactivated automatically in the destructor.
    TfClientId activate() {
        TfClientId clientId = TF_CLIENTID_NULL;
        HRESULT hr = mThreadMgr.get()->Activate(&clientId);
        if (FAILED(hr)) {
            throw COMError(hr, "ITfThreadMgr::Activate");
        }
        mClientId = clientId;
        return clientId;
    }

    // Queries the compartment manager of this thread manager.
    // Throws COMError when the interface is not available.
    TfCompartmentMgr compartmentMgr() const {
        ITfCompartmentMgr* compartmentMgr = nullptr;
        HRESULT hr = mThreadMgr.get()->QueryInterface(IID_ITfCompartmentMgr, reinterpret_cast<void**>(&compartmentMgr));
        ComPtr<ITfCompartmentMgr> acquiredCompartmentMgr(compartmentMgr);
        if (FAILED(hr)) {
            throw COMError(hr, "ITfThreadMgr::QueryInterface(IID_ITfCompartmentMgr)");
        }
        if (!acquiredCompartmentMgr) {
            throw COMError(E_POINTER, "ITfThreadMgr::QueryInterface(IID_ITfCompartmentMgr)");
        }
        return TfCompartmentMgr(acquiredCompartmentMgr.release());
    }

private:
    typedef HRESULT(WINAPI* PFN_TF_GetThreadMgr)(ITfThreadMgr**);

    TfThreadMgr(ITfThreadMgr* threadMgr, HMODULE module, bool ownsModule) noexcept
        : mThreadMgr(threadMgr),
          mModule(module),
          mOwnsModule(ownsModule),
          mClientId(TF_CLIENTID_NULL) {}

    void release() noexcept {
        if (mClientId != TF_CLIENTID_NULL && mThreadMgr) {
            mThreadMgr.get()->Deactivate();
            mClientId = TF_CLIENTID_NULL;
        }
        mThreadMgr.reset();
        if (mOwnsModule && mModule) {
            FreeLibrary(mModule);
            mModule = nullptr;
            mOwnsModule = false;
        }
    }

    ComPtr<ITfThreadMgr> mThreadMgr;
    HMODULE mModule;
    bool mOwnsModule;
    TfClientId mClientId;
};

#endif /* end of include guard: COM_TF_THREAD_MGR_HPP */
