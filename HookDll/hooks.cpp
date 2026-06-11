// hooks.cpp
// Installs inline hooks on recv / send / recvfrom / sendto / WSARecv / WSASend
// using MinHook (https://github.com/TsudaKageyu/minhook).
//
// Build notes:
//   - Link with ws2_32.lib
//   - Add MinHook sources (or .lib) to the project
//   - Compile as 64-bit (or 32-bit matching the target process)

#include "hooks.h"
#include "logger.h"
#include "hexdump.h"

#include <MinHook.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <sstream>
#include <string>

#pragma comment(lib, "ws2_32.lib")

// ── Original function pointers (filled by MinHook) ───────────────────────────

static fn_recv      orig_recv      = nullptr;
static fn_send      orig_send      = nullptr;
static fn_recvfrom  orig_recvfrom  = nullptr;
static fn_sendto    orig_sendto    = nullptr;
static fn_WSARecv   orig_WSARecv   = nullptr;
static fn_WSASend   orig_WSASend   = nullptr;

// ── Helpers ───────────────────────────────────────────────────────────────────

// Retrieve remote peer address string for a connected socket.
// Returns "?.?.?.?:0" if the socket is not connected (UDP without connect()).
static std::string peer_of(SOCKET s) {
    sockaddr_storage ss{};
    int len = sizeof(ss);
    if (getpeername(s, reinterpret_cast<sockaddr*>(&ss), &len) == 0) {
        char host[NI_MAXHOST] = {}, svc[NI_MAXSERV] = {};
        if (getnameinfo(reinterpret_cast<sockaddr*>(&ss), len,
                        host, sizeof(host),
                        svc,  sizeof(svc),
                        NI_NUMERICHOST | NI_NUMERICSERV) == 0) {
            return std::string(host) + ":" + svc;
        }
    }
    return "?:?";
}

// Build peer string from a sockaddr* (used by recvfrom/sendto hooks).
static std::string peer_of_addr(const sockaddr* sa, int sa_len) {
    if (!sa || sa_len <= 0) return "?:?";
    char host[NI_MAXHOST] = {}, svc[NI_MAXSERV] = {};
    if (getnameinfo(sa, sa_len, host, sizeof(host), svc, sizeof(svc),
                    NI_NUMERICHOST | NI_NUMERICSERV) == 0)
        return std::string(host) + ":" + svc;
    return "?:?";
}

static void log_traffic(const char* direction, SOCKET s,
                        const char* buf, int len, int flags,
                        const std::string& peer)
{
    std::ostringstream oss;
    oss << "[" << timestamp_now() << "] "
        << direction
        << "  sock=" << static_cast<UINT64>(s)
        << "  peer=" << peer
        << "  bytes=" << len
        << "  flags=0x" << std::hex << std::setw(4) << std::setfill('0') << flags
        << "\n"
        << hexdump(buf, len);
    Logger::instance().write(oss);
}

// ── Hook: recv ────────────────────────────────────────────────────────────────

static int WSAAPI hooked_recv(SOCKET s, char* buf, int len, int flags) {
    int ret = orig_recv(s, buf, len, flags);
    if (ret > 0) {
        // MSG_PEEK means data is NOT consumed — note it in the label
        const char* label = (flags & MSG_PEEK) ? "RECV(PEEK)" : "RECV";
        log_traffic(label, s, buf, ret, flags, peer_of(s));
    }
    return ret;
}

// ── Hook: send ────────────────────────────────────────────────────────────────

static int WSAAPI hooked_send(SOCKET s, const char* buf, int len, int flags) {
    int ret = orig_send(s, buf, len, flags);
    if (ret > 0)
        log_traffic("SEND", s, buf, ret, flags, peer_of(s));
    return ret;
}

// ── Hook: recvfrom ───────────────────────────────────────────────────────────

static int WSAAPI hooked_recvfrom(SOCKET s, char* buf, int len, int flags,
                                   sockaddr* from, int* fromlen) {
    int ret = orig_recvfrom(s, buf, len, flags, from, fromlen);
    if (ret > 0) {
        std::string peer = (from && fromlen)
                           ? peer_of_addr(from, *fromlen)
                           : peer_of(s);
        log_traffic("RECVFROM", s, buf, ret, flags, peer);
    }
    return ret;
}

// ── Hook: sendto ─────────────────────────────────────────────────────────────

static int WSAAPI hooked_sendto(SOCKET s, const char* buf, int len, int flags,
                                  const sockaddr* to, int tolen) {
    int ret = orig_sendto(s, buf, len, flags, to, tolen);
    if (ret > 0)
        log_traffic("SENDTO", s, buf, ret, flags, peer_of_addr(to, tolen));
    return ret;
}

// ── Hook: WSARecv ─────────────────────────────────────────────────────────────
// WSARecv may complete synchronously (return 0) or asynchronously (return
// SOCKET_ERROR with WSAGetLastError() == WSA_IO_PENDING).
// For the synchronous path we log immediately.
// For the async path a proper implementation would wrap the completion
// routine — here we note the pending call and log what was requested.

static int WSAAPI hooked_WSARecv(SOCKET s, LPWSABUF bufs, DWORD buf_count,
                                  LPDWORD bytes_recv, LPDWORD flags,
                                  LPWSAOVERLAPPED overlapped,
                                  LPWSAOVERLAPPED_COMPLETION_ROUTINE completion)
{
    int ret = orig_WSARecv(s, bufs, buf_count, bytes_recv, flags,
                           overlapped, completion);

    if (ret == 0 && bytes_recv && *bytes_recv > 0) {
        // Synchronous completion — data is already in the first buffer
        std::ostringstream oss;
        oss << "[" << timestamp_now() << "] WSARecv(sync)"
            << "  sock=" << static_cast<UINT64>(s)
            << "  peer=" << peer_of(s)
            << "  bytes=" << *bytes_recv << "\n";
        if (buf_count > 0 && bufs[0].buf && bufs[0].len > 0)
            oss << hexdump(bufs[0].buf,
                           static_cast<int>(std::min(*bytes_recv, bufs[0].len)));
        Logger::instance().write(oss);
    } else if (ret == SOCKET_ERROR &&
               WSAGetLastError() == WSA_IO_PENDING && overlapped) {
        std::ostringstream oss;
        oss << "[" << timestamp_now() << "] WSARecv(async-pending)"
            << "  sock=" << static_cast<UINT64>(s)
            << "  peer=" << peer_of(s)
            << "  [data will arrive in completion routine]";
        Logger::instance().write(oss);
    }
    return ret;
}

// ── Hook: WSASend ─────────────────────────────────────────────────────────────

static int WSAAPI hooked_WSASend(SOCKET s, LPWSABUF bufs, DWORD buf_count,
                                  LPDWORD bytes_sent, DWORD flags,
                                  LPWSAOVERLAPPED overlapped,
                                  LPWSAOVERLAPPED_COMPLETION_ROUTINE completion)
{
    // Log before calling original so we always capture the buffer content
    if (buf_count > 0 && bufs[0].buf && bufs[0].len > 0) {
        std::ostringstream oss;
        oss << "[" << timestamp_now() << "] WSASend"
            << "  sock=" << static_cast<UINT64>(s)
            << "  peer=" << peer_of(s)
            << "  req=" << bufs[0].len << "\n"
            << hexdump(bufs[0].buf, static_cast<int>(bufs[0].len));
        Logger::instance().write(oss);
    }
    return orig_WSASend(s, bufs, buf_count, bytes_sent, flags,
                        overlapped, completion);
}

// ── Install / remove ─────────────────────────────────────────────────────────

#define MH_ASSERT(expr)                                             \
    do {                                                             \
        MH_STATUS _s = (expr);                                       \
        if (_s != MH_OK) {                                           \
            std::ostringstream _e;                                   \
            _e << "MinHook error [" #expr "]: " << MH_StatusToString(_s); \
            Logger::instance().write(_e);                            \
            return false;                                            \
        }                                                            \
    } while(0)

bool hooks_install() {
    if (MH_Initialize() != MH_OK) return false;

    HMODULE ws2 = LoadLibraryA("ws2_32.dll");
    if (!ws2) return false;

#define HOOK(name)                                                        \
    MH_ASSERT(MH_CreateHook(                                              \
        GetProcAddress(ws2, #name),                                       \
        reinterpret_cast<LPVOID>(hooked_##name),                          \
        reinterpret_cast<LPVOID*>(&orig_##name)));                        \
    MH_ASSERT(MH_EnableHook(GetProcAddress(ws2, #name)));

    HOOK(recv)
    HOOK(send)
    HOOK(recvfrom)
    HOOK(sendto)
    HOOK(WSARecv)
    HOOK(WSASend)

#undef HOOK

    Logger::instance().write("hooks_install: all 6 hooks active (recv/send/recvfrom/sendto/WSARecv/WSASend)");
    return true;
}

void hooks_remove() {
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
    Logger::instance().write("hooks_remove: all hooks removed");
}
