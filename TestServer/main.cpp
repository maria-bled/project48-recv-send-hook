// TestServer/main.cpp
// Simple echo server. Supports TCP and UDP on the given port.
//
// Usage:
//   TestServer.exe tcp <port>
//   TestServer.exe udp <port>
//
// TCP: accepts one client, echoes back everything it receives.
// UDP: echoes each datagram back to the sender.

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#pragma comment(lib, "ws2_32.lib")

static void run_tcp(unsigned short port) {
    SOCKET srv = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (srv == INVALID_SOCKET) { printf("socket() failed\n"); return; }

    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(port);

    if (bind(srv, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        printf("bind() failed: %d\n", WSAGetLastError()); closesocket(srv); return;
    }
    listen(srv, 1);
    printf("[TCP server] Listening on port %hu ...\n", port);

    for (;;) {
        sockaddr_in cli_addr{};
        int cli_len = sizeof(cli_addr);
        SOCKET cli = accept(srv, reinterpret_cast<sockaddr*>(&cli_addr), &cli_len);
        if (cli == INVALID_SOCKET) continue;

        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &cli_addr.sin_addr, ip, sizeof(ip));
        printf("[TCP] Client connected: %s:%hu\n", ip, ntohs(cli_addr.sin_port));

        char buf[4096];
        int n;
        while ((n = recv(cli, buf, sizeof(buf), 0)) > 0) {
            buf[n] = '\0';
            printf("[TCP] Received %d bytes: %.*s\n", n, n, buf);
            send(cli, buf, n, 0);
        }
        printf("[TCP] Client disconnected\n");
        closesocket(cli);
    }
    closesocket(srv);
}

static void run_udp(unsigned short port) {
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET) { printf("socket() failed\n"); return; }

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(port);

    if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        printf("bind() failed: %d\n", WSAGetLastError()); closesocket(sock); return;
    }
    printf("[UDP server] Listening on port %hu ...\n", port);

    char buf[4096];
    sockaddr_in from{};
    int from_len = sizeof(from);

    for (;;) {
        int n = recvfrom(sock, buf, sizeof(buf) - 1, 0,
                         reinterpret_cast<sockaddr*>(&from), &from_len);
        if (n <= 0) continue;

        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &from.sin_addr, ip, sizeof(ip));
        buf[n] = '\0';
        printf("[UDP] %s:%hu -> %d bytes: %.*s\n",
               ip, ntohs(from.sin_port), n, n, buf);

        sendto(sock, buf, n, 0,
               reinterpret_cast<sockaddr*>(&from), from_len);
    }
    closesocket(sock);
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Usage: TestServer.exe <tcp|udp> <port>\n");
        return 1;
    }

    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    unsigned short port = static_cast<unsigned short>(atoi(argv[2]));
    if (_stricmp(argv[1], "udp") == 0)
        run_udp(port);
    else
        run_tcp(port);

    WSACleanup();
    return 0;
}
