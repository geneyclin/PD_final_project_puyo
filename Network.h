#ifndef NETWORK_H
#define NETWORK_H

#include <string>

#ifdef _WIN32
#include <winsock2.h>
typedef SOCKET SocketHandle;
const SocketHandle INVALID_SOCK = INVALID_SOCKET;
#else
typedef int SocketHandle;
const SocketHandle INVALID_SOCK = -1;
#endif

// 網路端點結構（紀錄 IP 與 Port，並重載 == 運算子）
struct NetEndpoint {
    std::string ip;
    int port;

    NetEndpoint() : ip("0.0.0.0"), port(0) {}
    NetEndpoint(const std::string& addr, int p) : ip(addr), port(p) {}

    bool operator==(const NetEndpoint& other) const {
        return ip == other.ip && port == other.port;
    }
};

// 初始化與釋放跨平台 Socket 環境（Linux 為無動作，Windows 呼叫 WSAStartup）
bool netInit();
void netCleanup();

// 建立與關閉 TCP / UDP Socket
SocketHandle netCreateTcp();
SocketHandle netCreateUdp();
void netClose(SocketHandle sock);

// 設定為非阻塞或阻塞模式 (Non-blocking / Blocking Socket)
bool netSetNonBlocking(SocketHandle sock);
bool netSetBlocking(SocketHandle sock);

// 綁定本地 Port（傳入 port = 0 代表由作業系統自動分配可用 Port）
bool netBind(SocketHandle sock, int port);

// 查詢 Socket 實際綁定的本地 Port
int netGetBoundPort(SocketHandle sock);

// 偵測本機區網 IP（供同區網 Hairpin NAT 雙通道打洞使用）
std::string netDetectLocalIp();

// TCP 伺服器與客戶端連線操作（用於中央 Server 帳號與世界紀錄）
bool netTcpListen(SocketHandle sock, int backlog);
SocketHandle netTcpAccept(SocketHandle listenSock, NetEndpoint& clientEp);
bool netTcpConnect(SocketHandle sock, const std::string& ip, int port);
bool netTcpSendLine(SocketHandle sock, const std::string& line);
bool netTcpRecvLine(SocketHandle sock, std::string& outLine);

// UDP 非阻塞收發操作（用於 UDP Hole Punching 與即時 P2P 對戰封包）
bool netUdpSendTo(SocketHandle sock, const NetEndpoint& target, const std::string& msg);
bool netUdpRecvFrom(SocketHandle sock, NetEndpoint& sender, std::string& outMsg);

#endif
