// dllmain.cpp
// Entry point of the injected DLL.
//
// On DLL_PROCESS_ATTACH:
//   1. Determine log file path (next to the target executable).
//   2. Open the logger.
//   3. Install Winsock hooks.
//
// On DLL_PROCESS_DETACH:
//   1. Remove hooks.
//   2. Close logger.

#include <windows.h>
#include "logger.h"
#include "hooks.h"

static DWORD WINAPI attach_thread(LPVOID) {
    // Build log path: <exe_dir>\hook_traffic.log
    wchar_t exe_path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);

    // Strip filename, append log name
    wchar_t* last_sep = wcsrchr(exe_path, L'\\');
    if (last_sep) *(last_sep + 1) = L'\0';
    wcscat_s(exe_path, L"hook_traffic.log");

    Logger::instance().open(exe_path);

    char narrow[MAX_PATH];
    WideCharToMultiByte(CP_UTF8, 0, exe_path, -1, narrow, sizeof(narrow), nullptr, nullptr);
    std::ostringstream oss;
    oss << "HookDll attached to PID " << GetCurrentProcessId()
        << "  log -> " << narrow;
    Logger::instance().write(oss);

    if (!hooks_install()) {
        Logger::instance().write("ERROR: hooks_install() failed — check MinHook and ws2_32 availability");
    }

    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hModule);
        // Do heavy work off the loader lock
        CloseHandle(CreateThread(nullptr, 0, attach_thread, nullptr, 0, nullptr));
        break;

    case DLL_PROCESS_DETACH:
        hooks_remove();
        Logger::instance().close();
        break;
    }
    return TRUE;
}
