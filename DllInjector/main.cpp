// DllInjector/main.cpp
// Classic CreateRemoteThread DLL injector.
//
// Usage:
//   DllInjector.exe <PID>          <dll_path>
//   DllInjector.exe <process.exe>  <dll_path>
//
// When a process name is given, the injector finds the first matching PID.
// The DLL path is resolved to an absolute path before injection so that
// LoadLibrary inside the target can find it.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <stdio.h>
#include <string>
#include <stdexcept>

#pragma comment(lib, "psapi.lib")

// ── Find PID by name ─────────────────────────────────────────────────────────

static DWORD find_pid(const wchar_t* name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32W pe{ sizeof(pe) };
    DWORD pid = 0;

    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, name) == 0) {
                pid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

// ── Inject ───────────────────────────────────────────────────────────────────

static void inject(DWORD pid, const wchar_t* dll_abs) {
    // 1. Open target process
    HANDLE hProc = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
        PROCESS_VM_OPERATION  | PROCESS_VM_WRITE | PROCESS_VM_READ,
        FALSE, pid);
    if (!hProc) throw std::runtime_error("OpenProcess failed");

    // 2. Allocate memory for DLL path string in target
    SIZE_T path_bytes = (wcslen(dll_abs) + 1) * sizeof(wchar_t);
    LPVOID remote_buf = VirtualAllocEx(hProc, nullptr, path_bytes,
                                       MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote_buf) { CloseHandle(hProc); throw std::runtime_error("VirtualAllocEx failed"); }

    // 3. Write the DLL path
    if (!WriteProcessMemory(hProc, remote_buf, dll_abs, path_bytes, nullptr)) {
        VirtualFreeEx(hProc, remote_buf, 0, MEM_RELEASE);
        CloseHandle(hProc);
        throw std::runtime_error("WriteProcessMemory failed");
    }

    // 4. Get address of LoadLibraryW in kernel32 (same in all processes, same arch)
    LPTHREAD_START_ROUTINE llw = reinterpret_cast<LPTHREAD_START_ROUTINE>(
        GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryW"));
    if (!llw) { VirtualFreeEx(hProc, remote_buf, 0, MEM_RELEASE); CloseHandle(hProc); throw std::runtime_error("LoadLibraryW not found"); }

    // 5. Create remote thread → LoadLibraryW(dll_path)
    HANDLE hThread = CreateRemoteThread(hProc, nullptr, 0, llw, remote_buf, 0, nullptr);
    if (!hThread) {
        VirtualFreeEx(hProc, remote_buf, 0, MEM_RELEASE);
        CloseHandle(hProc);
        throw std::runtime_error("CreateRemoteThread failed");
    }

    printf("[+] Remote thread created (TID=%lu). Waiting for LoadLibrary...\n",
           GetThreadId(hThread));
    WaitForSingleObject(hThread, 10000);

    DWORD exit_code = 0;
    GetExitCodeThread(hThread, &exit_code);
    printf("[+] Thread exit code: 0x%lX  (%s)\n",
           exit_code, exit_code ? "DLL loaded OK" : "LoadLibrary returned NULL — check path/bitness");

    CloseHandle(hThread);
    VirtualFreeEx(hProc, remote_buf, 0, MEM_RELEASE);
    CloseHandle(hProc);
}

// ── Main ─────────────────────────────────────────────────────────────────────

int wmain(int argc, wchar_t* argv[]) {
    if (argc < 3) {
        wprintf(L"Usage: DllInjector.exe <PID | process.exe> <dll_path>\n");
        wprintf(L"  e.g. DllInjector.exe 1234          HookDll.dll\n");
        wprintf(L"       DllInjector.exe TestClient.exe HookDll.dll\n");
        return 1;
    }

    // Resolve DLL to absolute path
    wchar_t dll_abs[MAX_PATH];
    if (!GetFullPathNameW(argv[2], MAX_PATH, dll_abs, nullptr)) {
        wprintf(L"[-] Cannot resolve DLL path: %s\n", argv[2]);
        return 1;
    }
    wprintf(L"[*] DLL absolute path: %s\n", dll_abs);

    // Determine target PID
    DWORD pid = 0;
    if (iswdigit(argv[1][0])) {
        pid = static_cast<DWORD>(_wtol(argv[1]));
    } else {
        pid = find_pid(argv[1]);
        if (!pid) {
            wprintf(L"[-] Process not found: %s\n", argv[1]);
            return 1;
        }
        wprintf(L"[*] Found PID %lu for '%s'\n", pid, argv[1]);
    }

    try {
        inject(pid, dll_abs);
        wprintf(L"[+] Injection complete. Check hook_traffic.log in the target's directory.\n");
    } catch (const std::exception& e) {
        DWORD err = GetLastError();
        printf("[-] Injection failed: %s  (GetLastError=%lu)\n", e.what(), err);
        return 1;
    }

    return 0;
}
