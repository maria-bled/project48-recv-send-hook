#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>

// Install all hooks via MinHook. Returns true on success.
bool hooks_install();

// Remove all hooks (call from DLL_PROCESS_DETACH).
void hooks_remove();

// ── Typedefs matching the real Winsock signatures ────────────────────────────

typedef int (WSAAPI* fn_recv)     (SOCKET, char*,       int, int);
typedef int (WSAAPI* fn_send)     (SOCKET, const char*, int, int);
typedef int (WSAAPI* fn_recvfrom) (SOCKET, char*,       int, int,
                                   sockaddr*, int*);
typedef int (WSAAPI* fn_sendto)   (SOCKET, const char*, int, int,
                                   const sockaddr*, int);
typedef int (WSAAPI* fn_WSARecv)  (SOCKET, LPWSABUF, DWORD, LPDWORD,
                                   LPDWORD, LPWSAOVERLAPPED,
                                   LPWSAOVERLAPPED_COMPLETION_ROUTINE);
typedef int (WSAAPI* fn_WSASend)  (SOCKET, LPWSABUF, DWORD, LPDWORD,
                                   DWORD,  LPWSAOVERLAPPED,
                                   LPWSAOVERLAPPED_COMPLETION_ROUTINE);
