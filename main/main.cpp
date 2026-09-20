#include <cstdio>
#include <cstring>
#include <exception>
#include <string>
#include <windows.h>
#include "argparse.hpp"
#include "com/bstr.hpp"
#include "com/com_initializer.hpp"
#include "com/enum_tf_input_processor_profiles.hpp"
#include "com/tf_input_processor_profile_mgr.hpp"
#include "com/tf_input_processor_profiles.hpp"
#include "com_error.hpp"
#include "err.hpp"
#include "log.hpp"
#include "shared_data.hpp"
#include "version.hpp"
#include "win32/event.hpp"
#include "win32/file.hpp"
#include "win32/file_mapping.hpp"
#include "win32/handle.hpp"
#include "win32/mapped_view.hpp"
#include "win32/mutex.hpp"
#include "win32/process.hpp"
#include "winapi_error.hpp"

int printUsage(const char* exeName) {
    const char* programName = exeName;
    for (const char* p = exeName; *p != '\0'; ++p) {
        if (*p == '\\' || *p == '/') {
            programName = p + 1;
        }
    }

    println("Usage:\n"
            "  %s [LANGID-{GUID}] [options]\n"
            "  %s -l | --list\n"
            "  %s -V | --version\n"
            "  %s -h | --help\n"
            "\n"
            "Arguments:\n"
            "  LANGID-{GUID}\n"
            "      Switch to the specified input method profile.\n"
            "\n"
            "Options:\n"
            "  -k, --keyboard <open|close>\n"
            "      Set the keyboard or IME open state.\n"
            "  -c, --conversion-mode <alphanumeric|native[,...]>\n"
            "      Set the conversion mode. 'native' selects native input,\n"
            "      while 'alphanumeric' selects half-width English input.\n"
            "  -g, --get-keyboard\n"
            "      Show the current keyboard open state and conversion mode.\n"
            "  --if LANGID-{GUID}\n"
            "      Apply the positional profile only when the current profile\n"
            "      matches this key.\n"
            "  --else LANGID-{GUID}\n"
            "      Apply this profile when the --if condition does not match.\n"
            "  -o FILE\n"
            "      Write query output to FILE instead of standard output.\n"
            "  -l, --list\n"
            "      List enabled keyboard input method profiles.\n"
            "  -V, --version\n"
            "      Show the program version.\n"
            "  -h, --help\n"
            "      Show this help message.\n"
            "\n"
            "With no arguments, show the current input method profile.\n"
            "Options can be combined, for example:\n"
            "  %s -k open -c native",
            programName,
            programName,
            programName,
            programName,
            programName);
    return ERR_INVALID_ARGUMENTS;
}

int listInputMethods(const char* argv0) {
    // Tracks the operation that failed so the legacy Err code can be reported.
    Err step = ERR_COM_INITIALIZE;
    try {
        ComInitializer comInitializer;

        step = ERR_CREATE_INPUT_PROCESSOR_PROFILES;
        TfInputProcessorProfiles profiles;

        step = ERR_CREATE_INPUT_PROCESSOR_PROFILE_MGR;
        TfInputProcessorProfileMgr profileMgr;

        step = ERR_ENUM_PROFILES;
        EnumTfInputProcessorProfiles enumerator = profileMgr.enumProfiles(0);

        TF_INPUTPROCESSORPROFILE profile = {};
        while (enumerator.next(profile)) {
            if (!IsEqualGUID(profile.catid, GUID_TFCAT_TIP_KEYBOARD) || !(profile.dwFlags & TF_IPP_FLAG_ENABLED)) {
                continue;
            }
            wchar_t langName[LOCALE_NAME_MAX_LENGTH] = {0};
            LCIDToLocaleName(MAKELCID(profile.langid, SORT_DEFAULT), langName, LOCALE_NAME_MAX_LENGTH, 0);
            Bstr desc;
            try {
                desc = profiles.getLanguageProfileDescription(profile.clsid, profile.langid, profile.guidProfile);
            } catch (const COMError& e) {
                LOG_ERROR("%s", e.what());
            }
            consolePrintW(L"%04X-{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X} %ls%ls%ls\r\n",
                profile.langid,
                profile.guidProfile.Data1,
                profile.guidProfile.Data2,
                profile.guidProfile.Data3,
                profile.guidProfile.Data4[0], profile.guidProfile.Data4[1],
                profile.guidProfile.Data4[2], profile.guidProfile.Data4[3],
                profile.guidProfile.Data4[4], profile.guidProfile.Data4[5],
                profile.guidProfile.Data4[6], profile.guidProfile.Data4[7],
                langName,
                desc ? L": " : L"",
                desc ? desc.c_str() : L"");
        }
        return OK;
    } catch (const COMError& e) {
        eprintln("%s: %s", argv0, e.what());
        LOG_ERROR("%s", e.what());
        return step;
    } catch (const std::exception& e) {
        eprintln("%s: %s", argv0, e.what());
        LOG_ERROR("%s", e.what());
        return step;
    }
}

int parseKey(const char* argv0, LANGID* langid, GUID* guidProfile, const char* key) {
    const char* langidStr = nullptr;
    const char* guidStr = nullptr;

    const char* dash = strchr(key, '-');
    if (!dash) {
        eprintln("%s: Invalid key format: %s", argv0, key);
        LOG_ERROR("Invalid key format: %s", key);
        return ERR_INVALID_ARGUMENTS;
    }

    langidStr = key;
    guidStr = dash + 1;
    *langid = (LANGID)std::strtoul(langidStr, NULL, 16);
    if (*langid == 0) {
        eprintln("%s: Invalid LANGID: %s", argv0, langidStr);
        LOG_ERROR("Invalid LANGID: %s", langidStr);
        return ERR_INVALID_ARGUMENTS;
    }

    LPOLESTR wszGuid = nullptr;
    int wideSize = 0;

    wideSize = MultiByteToWideChar(CP_ACP, 0, guidStr, -1, NULL, 0);
    if (wideSize > 0) {
        wszGuid = (LPOLESTR)CoTaskMemAlloc(wideSize * sizeof(WCHAR));
        if (!wszGuid) {
            eprintln("%s: Out of memory", argv0);
            LOG_ERROR("Out of memory");
            return ERR_OUT_OF_MEMORY;
        }
    }

    MultiByteToWideChar(CP_ACP, 0,  guidStr, -1, wszGuid, wideSize);
    HRESULT hr = CLSIDFromString(wszGuid, guidProfile);
    if (FAILED(hr)) {
        eprintln("%s: CLSIDFromString(\"%s\") failed with 0x%lx", argv0, guidStr, hr);
        LOG_ERROR("CLSIDFromString(\"%s\") failed with 0x%lx", guidStr, hr);
        CoTaskMemFree(wszGuid);
        return ERR_CLSID_FROM_STRING;
    }

    CoTaskMemFree(wszGuid);
    return OK;
}

int main(int argc, const char *argv[]) {
    int err = 0;

    CliArgs args;
    if (args.parse(argc - 1, argv + 1) != 0) {
        return printUsage(argv[0]);
    }

    SetLastError(0);

    if (args.verb == VERB_VERSION) {
        println("%s", VERSION_STRING);
        return 0;
    } else if (args.verb == VERB_LIST) {
        return listInputMethods(argv[0]);
    } else if (args.verb == VERB_HELP) {
        return printUsage(argv[0]);
    }

    logInit("main");

    // Tracks the operation that failed so the legacy Err code can be reported.
    Err step = ERR_CREATE_MUTEX;
    Mutex mutex;
    FileMapping mapFile;
    MappedView sharedDataView;
    SharedData* pSharedData = NULL;
    Event event;
    HWND hForegroundWindow = NULL;
    DWORD dwThreadId = 0;
    DWORD dwProcessId = 0;
    Process foregroundProcess;
    BOOL isWow64 = FALSE;
    UINT uMsg = 0;
    Process injectorProcess;

    try {
        // Use a named mutex for serialization (auto-released when process dies,
        // unlike file mapping which can leak when hook DLL remains in target)
        step = ERR_CREATE_MUTEX;
        mutex = Mutex::create("Local\\IMControlMutex");

        const WaitResult mutexResult = mutex.wait(10000);
        if (mutexResult != WaitResult::Signaled) {
            eprintln("%s: Timed out waiting for mutex.", argv[0]);
            LOG_ERROR("Timed out waiting for mutex");
            if (mutexResult == WaitResult::Abandoned) {
                // The previous owner died while holding the mutex, so this
                // thread owns it now and must release it before returning;
                // otherwise ownership would survive until the thread exits.
                try {
                    mutex.release();
                } catch (const WinAPIError& e) {
                    LOG_ERROR("%s", e.what());
                }
            }
            return ERR_MUTEX_TIMEOUT;
        }

        // Open shared memory for data sharing (no longer used as singleton guard)
        step = ERR_CREATE_FILE_MAPPING;
        mapFile = FileMapping::create(SHARED_DATA_NAME, sizeof(SharedData));

        // Create a shared memory object to store the IME profile data.
        step = ERR_MAP_VIEW_OF_FILE;
        sharedDataView = mapFile.map(FILE_MAP_ALL_ACCESS, sizeof(SharedData));
        pSharedData = sharedDataView.as<SharedData>();
        new (pSharedData) SharedData();

        step = ERR_CREATE_EVENT;
        event = Event::create("Local\\IMControlDoneEvent", true, false);
        event.clear();

        step = ERR_GET_FOREGROUND_WINDOW;
        hForegroundWindow = GetForegroundWindow();
        if (hForegroundWindow == nullptr) {
            throw WinAPIError(GetLastError(), "GetForegroundWindow");
        }

        // Get the thread ID of the foreground window.
        step = ERR_GET_WINDOW_THREAD_PROCESS_ID;
        dwThreadId = GetWindowThreadProcessId(hForegroundWindow, &dwProcessId);
        if (dwThreadId == 0) {
            throw WinAPIError(GetLastError(), "GetWindowThreadProcessId");
        }

        step = ERR_OPEN_PROCESS;
        foregroundProcess = Process::open(dwProcessId, PROCESS_QUERY_INFORMATION);

        step = ERR_IS_WOW64_PROCESS;
        if (!IsWow64Process(foregroundProcess.processHandle(), &isWow64)) {
            throw WinAPIError(GetLastError(), "IsWow64Process");
        }

        // Register a message to be used for the hook.
        step = ERR_REGISTER_WINDOW_MESSAGE;
        uMsg = RegisterWindowMessage("IMControlWndMsg");
        if (uMsg == 0) {
            throw WinAPIError(GetLastError(), "RegisterWindowMessage");
        }

        // Initialize the shared data structure.
        pSharedData->verb = args.verb;
        pSharedData->hForegroundWindow = hForegroundWindow;
        pSharedData->dwThreadId = dwThreadId;
        pSharedData->uMsg = uMsg;

        if (args.key) {
            err = parseKey(argv[0], &pSharedData->langid.emplace(), &pSharedData->guidProfile.emplace(), args.key);
            if (err) {
                eprintln("%s: Failed to parse key: %s", argv[0], args.key);
                LOG_ERROR("Failed to parse key: %s", args.key);
            }
        }

        if (!err && args.ifKey) {
            LANGID ifLangId;
            GUID ifGuidProfile;
            err = parseKey(argv[0], &ifLangId, &ifGuidProfile, args.ifKey);
            if (err) {
                eprintln("%s: Failed to parse if key: %s", argv[0], args.ifKey);
                LOG_ERROR("Failed to parse if key: %s", args.ifKey);
            } else {
                pSharedData->ifLangId = ifLangId;
                pSharedData->ifGuidProfile = ifGuidProfile;
            }
        }

        if (!err && args.elseKey) {
            LANGID elseLangId;
            GUID elseGuidProfile;
            err = parseKey(argv[0], &elseLangId, &elseGuidProfile, args.elseKey);
            if (err) {
                eprintln("%s: Failed to parse else key: %s", argv[0], args.elseKey);
                LOG_ERROR("Failed to parse else key: %s", args.elseKey);
            } else {
                pSharedData->elseLangId = elseLangId;
                pSharedData->elseGuidProfile = elseGuidProfile;
            }
        }

        if (args.keyboardOpenClose) {
            pSharedData->keyboardOpenClose = *args.keyboardOpenClose;
        }

        pSharedData->getKeyboardState = args.getKeyboardState;

        if (args.conversionMode) {
            const char* mode = strtok((char*)args.conversionMode, ",");
            while (mode != NULL && !err) {
                if (strcmp(mode, "alphanumeric") == 0) {
                    pSharedData->conversionModeNative = false;
                } else if (strcmp(mode, "native") == 0) {
                    pSharedData->conversionModeNative = true;
                } else {
                    pSharedData->conversionModeNative = std::nullopt;
                    eprintln("%s: Invalid conversion mode: %s", argv[0], mode);
                    LOG_ERROR("Invalid conversion mode: %s", mode);
                    err = ERR_INVALID_ARGUMENTS;
                }
                mode = strtok(NULL, ",");
            }
        }

        const char* bitness = nullptr;
        std::string injectorPath;
        DWORD injectorPathBytes = 0;
        if (!err) {
            bitness = isWow64 ? "32" : "64";

            injectorPath.resize(65536);
            step = ERR_GET_MODULE_FILE_NAME;
            injectorPathBytes = GetModuleFileNameA(NULL, &injectorPath[0], (DWORD)injectorPath.size());
            if (injectorPathBytes == 0) {
                throw WinAPIError(GetLastError(), "GetModuleFileNameA");
            }
        }

        if (!err) {
            injectorPath.resize(injectorPathBytes);
            size_t pos = injectorPath.rfind('\\');
            if (pos != std::string::npos) {
                injectorPath.resize(pos + 1);
            }
            injectorPath += "im-control-injector-";
            injectorPath += bitness;
            injectorPath += ".exe";

            LOG_INFO("Calling %s", injectorPath.c_str());

            step = ERR_CREATE_PROCESS;
            injectorProcess = Process::spawn(injectorPath.c_str());
        }
    } catch (const std::exception& e) {
        eprintln("%s: %s", argv[0], e.what());
        LOG_ERROR("%s", e.what());
        err = step;
    }

    // if (!err) {
    //     LOG_INFO("Waiting for injector to finish...");
    //     while (true) {
    //         WaitResult res = injectorProcess.wait(50);
    //         if (res == WaitResult::Failed) {
    //             eprintln("%s: WaitForSingleObject() failed with 0x%lx.", argv[0], GetLastError());
    //             LOG_ERROR("WaitForSingleObject() failed with 0x%lx", GetLastError());
    //             err = ERR_WAIT_FOR_SINGLE_OBJECT;
    //             break;
    //         } else if (res == WaitResult::Timeout) {
    //             Sleep(50);
    //         } else {
    //             break;
    //         }
    //     }
    //     LOG_INFO("Injector finished.");
    // }
    //
    // if (!err) {
    //     DWORD exitCode = 0;
    //     if (GetExitCodeProcess(injectorProcess.processHandle(), &exitCode)) {
    //         if (exitCode != 0) {
    //             eprintln("%s: injector exited with code %lu.", argv[0], exitCode);
    //             LOG_ERROR("injector exited with code %lu", exitCode);
    //             err = (int)exitCode;
    //         }
    //     }
    // }

    if (!err) {
        LOG_INFO("Waiting for injector to finish...");
        switch (event.wait(10000)) {
            case WaitResult::Signaled:
                LOG_INFO("Injector finished.");
                err = (int)pSharedData->err;
                if (err != 0) {
                    eprintln("%s: hook exited with code %d.", argv[0], err);
                    LOG_ERROR("injector exited with code %d", err);
                }
                break;
            case WaitResult::Timeout:
                eprintln("%s: Timed out waiting for injector (10s).", argv[0]);
                LOG_ERROR("Timed out waiting for injector (10s)");
                err = ERR_SEND_MESSAGE_TIMEOUT_TIMED_OUT;
                break;
            case WaitResult::Failed:
                eprintln("%s: WaitForSingleObject() failed with 0x%lx.", argv[0], GetLastError());
                LOG_ERROR("WaitForSingleObject() failed with 0x%lx", GetLastError());
                err = ERR_WAIT_FOR_SINGLE_OBJECT;
                break;
            default:
                eprintln("%s: WaitForSingleObject() returned unexpected value 0x%lx.", argv[0], (unsigned long)WAIT_ABANDONED);
                LOG_ERROR("WaitForSingleObject() returned unexpected value 0x%lx", (unsigned long)WAIT_ABANDONED);
                err = ERR_WAIT_FOR_SINGLE_OBJECT;
                break;
        }
    }

    if (!err && args.getKeyboardState) {
        if (pSharedData->keyboardOpenClose.has_value()) {
            FILE* outfile = stdout;
            File outputFile;
            if (args.outputFile) {
                try {
                    outputFile = File::open(args.outputFile, "w");
                    outfile = outputFile.get();
                } catch (const WinAPIError& e) {
                    // Writing the query result to a file is best effort: report
                    // the failure without changing the exit code.
                    eprintln("%s: fopen(\"%s\") %s.", argv[0], args.outputFile, e.what());
                    LOG_ERROR("fopen(\"%s\") %s", args.outputFile, e.what());
                    outfile = NULL;
                }
            }
            if (outfile) {
                if (*pSharedData->keyboardOpenClose) {
                    if (pSharedData->conversionModeNative.has_value() && *pSharedData->conversionModeNative) {
                        fprintln(outfile, "open native");
                    } else {
                        fprintln(outfile, "open alphanumeric");
                    }
                } else {
                    fprintln(outfile, "close");
                }
            }
        } else {
            eprintln("%s: Failed to query keyboard state.", argv[0]);
            LOG_ERROR("Failed to query keyboard state");
            err = ERR_QUERY_KEYBOARD_STATE;
        }
    } else if (!err && args.verb == VERB_CURRENT) {
        if (pSharedData->langid && pSharedData->guidProfile) {
            FILE* outfile = stdout;
            File outputFile;
            if (args.outputFile) {
                try {
                    outputFile = File::open(args.outputFile, "w");
                    outfile = outputFile.get();
                } catch (const WinAPIError& e) {
                    eprintln("%s: fopen(\"%s\") %s.", argv[0], args.outputFile, e.what());
                    LOG_ERROR("fopen(\"%s\") %s", args.outputFile, e.what());
                    outfile = NULL;
                }
            }
            if (outfile) {
                fprintln(outfile, "%04X-{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
                    *pSharedData->langid,
                    pSharedData->guidProfile->Data1,
                    pSharedData->guidProfile->Data2,
                    pSharedData->guidProfile->Data3,
                    pSharedData->guidProfile->Data4[0], pSharedData->guidProfile->Data4[1],
                    pSharedData->guidProfile->Data4[2], pSharedData->guidProfile->Data4[3],
                    pSharedData->guidProfile->Data4[4], pSharedData->guidProfile->Data4[5],
                    pSharedData->guidProfile->Data4[6], pSharedData->guidProfile->Data4[7]
                );
            }
        }
    }

    LOG_INFO("Cleaning up...");

    // The other owners are released first, matching the original cleanup order:
    // the mutex stays held until the shared resources are gone, so a concurrent
    // invocation cannot start while they are still open.
    injectorProcess.reset();
    foregroundProcess.reset();
    event.reset();
    pSharedData = NULL;
    sharedDataView.reset();
    mapFile.reset();

    if (mutex) {
        try {
            mutex.release();
        } catch (const WinAPIError& e) {
            // Releasing is best effort: the kernel frees the mutex when the
            // process exits, so this must not change the exit code.
            LOG_ERROR("%s", e.what());
        }
    }

    LOG_INFO("Exiting with code %d", err);

    return err;
}

#ifdef IM_CONTROL_GUI
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    int ret = main(__argc, const_cast<const char**>(__argv));
    consoleFree();
    return ret;
}
#endif
