#include "Network.h"
#include <cstring>

#ifdef _WIN32
#include <ws2tcpip.h>
typedef int SockLenType;
#else
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
typedef socklen_t SockLenType;
#endif

bool netInit() {
#ifdef _WIN32
    WSADATA wsaData;
    return WSAStartup(MAKEWORD(2, 2), &wsaData) == 0;
#else
    return true;
#endif
}

void netCleanup() {
#ifdef _WIN32
    WSACleanup();
#endif
}

SocketHandle netCreateTcp() {
    SocketHandle s = socket(AF_INET, SOCK_STREAM, 0);
    if (s != INVALID_SOCK) {
        int opt = 1;
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));
    }
    return s;
}

SocketHandle netCreateUdp() {
    return socket(AF_INET, SOCK_DGRAM, 0);
}

void netClose(SocketHandle sock) {
    if (sock == INVALID_SOCK) {
        return;
    }
#ifdef _WIN32
    closesocket(sock);
#else
    close(sock);
#endif
}

bool netSetNonBlocking(SocketHandle sock) {
    if (sock == INVALID_SOCK) {
        return false;
    }
#ifdef _WIN32
    u_long mode = 1;
    return ioctlsocket(sock, FIONBIO, &mode) == 0;
#else
    int flags = fcntl(sock, F_GETFL, 0);
    if (flags < 0) {
        return false;
    }
    return fcntl(sock, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

bool netSetBlocking(SocketHandle sock) {
    if (sock == INVALID_SOCK) {
        return false;
    }
#ifdef _WIN32
    u_long mode = 0;
    return ioctlsocket(sock, FIONBIO, &mode) == 0;
#else
    int flags = fcntl(sock, F_GETFL, 0);
    if (flags < 0) {
        return false;
    }
    return fcntl(sock, F_SETFL, flags & (~O_NONBLOCK)) == 0;
#endif
}

bool netBind(SocketHandle sock, int port) {
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<unsigned short>(port));
    return bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0;
}

int netGetBoundPort(SocketHandle sock) {
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    SockLenType len = sizeof(addr);
    if (getsockname(sock, reinterpret_cast<sockaddr*>(&addr), &len) == 0) {
        return static_cast<int>(ntohs(addr.sin_port));
    }
    return 0;
}

std::string netDetectLocalIp() {
    SocketHandle tmp = netCreateUdp();
    if (tmp == INVALID_SOCK) {
        return "127.0.0.1";
    }

    sockaddr_in remote;
    std::memset(&remote, 0, sizeof(remote));
    remote.sin_family = AF_INET;
    remote.sin_port = htons(53);
    remote.sin_addr.s_addr = inet_addr("8.8.8.8");

    std::string localIp = "127.0.0.1";
    if (connect(tmp, reinterpret_cast<sockaddr*>(&remote), sizeof(remote)) == 0) {
        sockaddr_in localAddr;
        std::memset(&localAddr, 0, sizeof(localAddr));
        SockLenType len = sizeof(localAddr);
        if (getsockname(tmp, reinterpret_cast<sockaddr*>(&localAddr), &len) == 0) {
            const char* ipStr = inet_ntoa(localAddr.sin_addr);
            if (ipStr != NULL) {
                localIp = ipStr;
            }
        }
    }
    netClose(tmp);
    return localIp;
}

bool netTcpListen(SocketHandle sock, int backlog) {
    return listen(sock, backlog) == 0;
}

SocketHandle netTcpAccept(SocketHandle listenSock, NetEndpoint& clientEp) {
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    SockLenType len = sizeof(addr);
    SocketHandle clientSock = accept(listenSock, reinterpret_cast<sockaddr*>(&addr), &len);
    if (clientSock != INVALID_SOCK) {
        // Windows 的 accept() 會繼承 listenSock 的非阻塞屬性，必須轉回阻塞模式以便完整收發資料
        netSetBlocking(clientSock);
        const char* ipStr = inet_ntoa(addr.sin_addr);
        clientEp.ip = (ipStr != NULL) ? ipStr : "0.0.0.0";
        clientEp.port = static_cast<int>(ntohs(addr.sin_port));
    }
    return clientSock;
}

bool netTcpConnect(SocketHandle sock, const std::string& ip, int port) {
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<unsigned short>(port));
    addr.sin_addr.s_addr = inet_addr(ip.c_str());
    if (addr.sin_addr.s_addr == INADDR_NONE) {
        return false;
    }
    return connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0;
}

bool netTcpSendLine(SocketHandle sock, const std::string& line) {
    std::string data = line + "\n";
    int totalSent = 0;
    int totalLen = static_cast<int>(data.length());
    while (totalSent < totalLen) {
        int n = send(sock, data.c_str() + totalSent, totalLen - totalSent, 0);
        if (n <= 0) {
            return false;
        }
        totalSent += n;
    }
    return true;
}

bool netTcpRecvLine(SocketHandle sock, std::string& outLine) {
    outLine = "";
    char ch = 0;
    while (true) {
        int n = recv(sock, &ch, 1, 0);
        if (n <= 0) {
            return !outLine.empty();
        }
        if (ch == '\n') {
            break;
        }
        if (ch != '\r') {
            outLine += ch;
        }
    }
    return true;
}

bool netUdpSendTo(SocketHandle sock, const NetEndpoint& target, const std::string& msg) {
    if (sock == INVALID_SOCK || target.port <= 0) {
        return false;
    }
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<unsigned short>(target.port));
    addr.sin_addr.s_addr = inet_addr(target.ip.c_str());
    if (addr.sin_addr.s_addr == INADDR_NONE) {
        return false;
    }
    int sent = sendto(sock, msg.c_str(), static_cast<int>(msg.length()), 0,
                      reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    return sent >= 0;
}

bool netUdpRecvFrom(SocketHandle sock, NetEndpoint& sender, std::string& outMsg) {
    char buf[1024];
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    SockLenType len = sizeof(addr);

    int n = recvfrom(sock, buf, sizeof(buf) - 1, 0,
                     reinterpret_cast<sockaddr*>(&addr), &len);
    if (n <= 0) {
        return false;
    }
    buf[n] = '\0';
    outMsg = std::string(buf, n);

    const char* ipStr = inet_ntoa(addr.sin_addr);
    sender.ip = (ipStr != NULL) ? ipStr : "0.0.0.0";
    sender.port = static_cast<int>(ntohs(addr.sin_port));
    return true;
}
