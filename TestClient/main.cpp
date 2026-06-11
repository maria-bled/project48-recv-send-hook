// TestClient/main.cpp
// Interactive echo client. Supports TCP and UDP.
//
// Usage:
//   TestClient.exe tcp <host> <port>
//   TestClient.exe udp <host> <port>
//
// Type messages, press Enter to send. The server echoes them back.
// Type "quit" or press Ctrl+C to exit.
// Inject HookDll.dll into this process to observe all send/recv calls.

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#pragma comment(lib, "ws2_32.lib")

static void run_tcp(const char* host, unsigned short port) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) { printf("socket() failed\n"); return; }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    inet_pton(AF_INET, host, &addr.sin_addr);

    if (connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        printf("connect() failed: %d\n", WSAGetLastError());
        closesocket(s); return;
    }
    printf("[TCP] Connected to %s:%hu\n", host, port);
    printf("Type messages (\"quit\" to exit):\n");

    char line[1024];
    while (fgets(line, sizeof(line), stdin)) {
        int len = static_cast<int>(strlen(line));
        // Strip newline
        if (len > 0 && line[len - 1] == '\n') line[--len] = '\0';
        if (_stricmp(line, "quit") == 0) break;

        int sent = send(s, line, len, 0);
        if (sent <= 0) { printf("send() failed\n"); break; }

        char reply[4096];
        int n = recv(s, reply, sizeof(reply) - 1, 0);
        if (n <= 0) { printf("Connection closed by server\n"); break; }
        reply[n] = '\0';
        printf("[Echo] %s\n", reply);
    }
    closesocket(s);
}

static void run_udp(const char* host, unsigned short port) {
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) { printf("socket() failed\n"); return; }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    inet_pton(AF_INET, host, &addr.sin_addr);

    // connect() on UDP socket so getpeername() works inside the hook
    connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    printf("[UDP] Ready to send to %s:%hu\n", host, port);
    printf("Type messages (\"quit\" to exit):\n");

    char line[1024];
    while (fgets(line, sizeof(line), stdin)) {
        int len = static_cast<int>(strlen(line));
        if (len > 0 && line[len - 1] == '\n') line[--len] = '\0';
        if (_stricmp(line, "quit") == 0) break;

        // Use sendto to demonstrate recvfrom/sendto hook
        sendto(s, line, len, 0,
               reinterpret_cast<sockaddr*>(&addr), sizeof(addr));

        char reply[4096];
        sockaddr_in from{};
        int from_len = sizeof(from);
        int n = recvfrom(s, reply, sizeof(reply) - 1, 0,
                         reinterpret_cast<sockaddr*>(&from), &from_len);
        if (n > 0) {
            reply[n] = '\0';
            printf("[Echo] %s\n", reply);
        }
    }
    closesocket(s);
}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        printf("Usage: TestClient.exe <tcp|udp> <host> <port>\n");
        printf("  e.g. TestClient.exe tcp 127.0.0.1 9000\n");
        return 1;
    }

    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    unsigned short port = static_cast<unsigned short>(atoi(argv[3]));
    if (_stricmp(argv[1], "udp") == 0)
        run_udp(argv[2], port);
    else
        run_tcp(argv[2], port);

    WSACleanup();
    return 0;
}
