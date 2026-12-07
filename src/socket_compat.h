// Minimal cross-platform BSD/WinSock socket compatibility shim.
//
// The CLX receiver reads a UDP stream. Windows uses WinSock2; macOS/Linux use
// the POSIX sockets API. This header papers over the differences so the
// receiver source is identical on every platform.
#pragma once

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <WinSock2.h>
#include <Ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

namespace clxsock {
inline int last_error() { return WSAGetLastError(); }
inline int close_socket(SOCKET s) { return ::closesocket(s); }
// WinSock needs explicit startup/teardown; POSIX does not.
inline bool startup() {
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
}
inline void cleanup() { WSACleanup(); }
// Lets a blocking recvfrom() return now and then, so the receive thread can
// send waveform requests and notice it should stop.
inline void set_recv_timeout(SOCKET s, int ms) {
    DWORD timeout = (DWORD)ms;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));
}
inline bool is_timeout(int err) { return err == WSAETIMEDOUT || err == WSAEWOULDBLOCK; }
}  // namespace clxsock

#else  // POSIX (macOS / Linux)

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <sys/time.h>

#include <cerrno>
#include <cstring>

// Map the WinSock spellings the shared source uses onto POSIX equivalents.
using SOCKET = int;
#ifndef INVALID_SOCKET
#define INVALID_SOCKET (-1)
#endif
#ifndef SOCKET_ERROR
#define SOCKET_ERROR (-1)
#endif

namespace clxsock {
inline int last_error() { return errno; }
inline int close_socket(SOCKET s) { return ::close(s); }
inline bool startup() { return true; }  // no-op on POSIX
inline void cleanup() {}
inline void set_recv_timeout(SOCKET s, int ms) {
    timeval timeout{};
    timeout.tv_sec = ms / 1000;
    timeout.tv_usec = (ms % 1000) * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
}
inline bool is_timeout(int err) { return err == EAGAIN || err == EWOULDBLOCK || err == EINTR; }
}  // namespace clxsock

#endif
