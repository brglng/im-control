#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>
#include <windows.h>
#include <msctf.h>
#include "err.hpp"
#include "log.hpp"
#include "shared_data.hpp"
#include "win32/file_mapping.hpp"
#include "win32/mapped_view.hpp"
#include "win32/module.hpp"
#include "win32/windows_hook.hpp"

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    int err = OK;

    SetLastError(0);

#ifdef _WIN64
    logInit("injector64");
#else
    logInit("injector32");
#endif

    // Tracks the operation that failed so the legacy Err code can be reported.
    Err step = ERR_OPEN_FILE_MAPPING;
    FileMapping mapFile;
    MappedView sharedDataView;
    SharedData* pSharedData = nullptr;
    Module hookModule;
    WindowsHook hook;
    HWND hForegroundWindow = nullptr;
    DWORD dwThreadId = 0;
    UINT uMsg = 0;
    std::string dllPath;
    DWORD dllPathBytes = 0;

    try {
        step = ERR_OPEN_FILE_MAPPING;
        mapFile = FileMapping::open(SHARED_DATA_NAME, FILE_MAP_ALL_ACCESS);

        // Map the shared memory object to the process's address space.
        step = ERR_MAP_VIEW_OF_FILE;
        sharedDataView = mapFile.map(FILE_MAP_ALL_ACCESS, sizeof(SharedData));
        pSharedData = sharedDataView.as<SharedData>();

        hForegroundWindow = pSharedData->hForegroundWindow;
        dwThreadId = pSharedData->dwThreadId;
        uMsg = pSharedData->uMsg;

        step = ERR_GET_MODULE_FILE_NAME;
        dllPath.resize(65536);
        dllPathBytes = GetModuleFileNameA(NULL, &dllPath[0], (DWORD)dllPath.size());
        if (dllPathBytes == 0) {
            throw WinAPIError(GetLastError(), "GetModuleFileNameA");
        }

        step = ERR_LOAD_LIBRARY;
        dllPath.resize(dllPathBytes);
        size_t pos = dllPath.rfind('\\');
        if (pos != std::string::npos) {
            dllPath.resize(pos + 1);
        }
        dllPath += "im-control-hook-";
#ifdef _WIN64
        dllPath += "64.dll";
#else
        dllPath += "32.dll";
#endif
        hookModule = Module::load(dllPath.c_str());

        step = ERR_GET_PROC_ADDRESS;
        HOOKPROC hookProc = hookModule.getProcAddress<HOOKPROC>("IMControl_WndProcHook");

        // Set a hook to intercept the window message.
        step = ERR_SET_WINDOWS_HOOK_EX;
        hook = WindowsHook::install(WH_CALLWNDPROC, hookProc, hookModule.get(), dwThreadId);
    } catch (const std::exception& e) {
        LOG_ERROR("%s", e.what());
        err = step;
    }

    if (!err) {
        // Send the input language change request message to the foreground window, and wait for the message to be processed.
        LOG_INFO("Sending message to foreground window: hwnd=%p, message=0x%x", hForegroundWindow, uMsg);
        DWORD_PTR dwResult = 0;
        LRESULT lSendResult = SendMessageTimeout(hForegroundWindow,
                                                 uMsg,
                                                 0,
                                                 0,
                                                 SMTO_ABORTIFHUNG,
                                                 10000,
                                                 &dwResult);
        LOG_INFO("SendMessageTimeout() returned 0x%lx, result=0x%llx", lSendResult, (uint64_t)dwResult);
        if (lSendResult == 0) {
            DWORD dwError = GetLastError();
            if (dwError == WAIT_TIMEOUT) {
                LOG_WARN("SendMessageTimeout() timed out");
                err = ERR_SEND_MESSAGE_TIMEOUT_TIMED_OUT;
            } else {
                LOG_ERROR("SendMessageTimeout() failed with 0x%lx", dwError);
                err = ERR_SEND_MESSAGE_TIMEOUT_FAIL_AFTER_WAIT;
            }
        } else {
            if (dwResult != 0) {
                LOG_ERROR("SendMessageTimeout() returned 0x%llx", (uint64_t)dwResult);
                err = ERR_SEND_MESSAGE_TIMEOUT;
            }
        }
    }

    LOG_INFO("Exiting with code %d", err);

    return err;
}
