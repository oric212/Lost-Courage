// The two systems' sockets under one set of names (Windows' where they differ).
#pragma once
#include <cstddef>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib,"ws2_32.lib")
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR,12)
#endif
namespace sockets {
using Length=int;
inline bool start() {WSADATA data;return !WSAStartup(MAKEWORD(2,2),&data);}
inline void end() {WSACleanup();}
inline int lastError() {return WSAGetLastError();}
inline int poll(WSAPOLLFD* sockets,std::size_t count,int ms) {return WSAPoll(sockets,ULONG(count),ms);}
inline unsigned char* bytes(in6_addr& a) {return a.u.Byte;}
inline const unsigned char* bytes(const in6_addr& a) {return a.u.Byte;}
// A datagram to a port nobody listens on would make the next receive fail; it is only a lost packet.
inline void ignoreRefusals(SOCKET s) {
    BOOL report=FALSE;DWORD returned=0;
    WSAIoctl(s,SIO_UDP_CONNRESET,&report,sizeof report,nullptr,0,&returned,nullptr,nullptr);
}
}
#else
#include <arpa/inet.h>
#include <cerrno>
#include <cstddef>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
using SOCKET=int;
using WSAPOLLFD=pollfd;
constexpr SOCKET INVALID_SOCKET=-1;
inline int closesocket(SOCKET s) {return ::close(s);}
namespace sockets {
using Length=socklen_t;
inline bool start() {return true;}
inline void end() {}
inline int lastError() {return errno;}
inline int poll(pollfd* sockets,std::size_t count,int ms) {return ::poll(sockets,nfds_t(count),ms);}
inline unsigned char* bytes(in6_addr& a) {return a.s6_addr;}
inline const unsigned char* bytes(const in6_addr& a) {return a.s6_addr;}
inline void ignoreRefusals(SOCKET) {} // Reported to connected sockets only.
}
#endif
