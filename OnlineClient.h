#ifndef ONLINECLIENT_H
#define ONLINECLIENT_H

#include <string>
#include <vector>
#include "Network.h"
#include "Player.h"

// 可靠 UDP 事件重傳佇列項目（確保 SEED、GARBAGE、TOPOUT 在 UDP 上絕不掉包）
struct ReliableUdpEvent {
    int seq;
    std::string body;
    int ticksUntilResend;
};

// 世界伺服器上等待中的對戰房間資訊（供選單顯示房間列表）
struct RoomInfo {
    int roomId;
    std::string hostName;
    int targetWins;
};

class OnlineClient {
private:
    std::string serverIp;
    int serverPort;
    std::string loggedUser;
    bool isLoggedIn;
    int userWins;
    int userLosses;
    int userBestChain;
    int userHighScore;

    // 單次 TCP 請求輔助
    bool sendTcpRequest(const std::string& req, std::vector<std::string>& respLines) const;

    // UDP Hole Punching 打洞程序
    bool performUdpHolePunch(SocketHandle udpSock, int roomId, int myRole,
                             const NetEndpoint& serverEp,
                             const NetEndpoint& peerPubEp,
                             const NetEndpoint& peerLanEp,
                             NetEndpoint& lockedPeerEp,
                             bool& useServerRelay) const;

    // 線上 P2P 即時對戰主迴圈（roomId == 0 代表免 Server IP 直連模式，不回報世界伺服器）
    void runOnlineMatch(SocketHandle udpSock, int roomId, int myRole,
                        const std::string& myPlayerName,
                        const std::string& opponentName, int targetWins,
                        const NetEndpoint& serverEp,
                        const NetEndpoint& lockedPeerEp,
                        bool useServerRelay);

    // 繪製線上對戰畫面（左方我方、右方遠端對手，並標示 P2P 連線模式）
    void renderOnlineBattleFrame(const Player& me, const Player& peer,
                                 int roundNumber, int targetWins,
                                 const std::string& connTag) const;

public:
    OnlineClient();

    // ---- 伺服器設定與帳號（供 FTXUI 選單呼叫，成功回傳 true，message 為結果說明）----
    bool setServer(const std::string& ip, const std::string& portText, std::string& message);
    std::string getServerIp() const;
    int getServerPort() const;
    bool testConnection(std::string& message) const;

    bool registerAccount(const std::string& user, const std::string& pass,
                         const std::string& confirm, std::string& message);
    bool login(const std::string& user, const std::string& pass, std::string& message);
    void logout();

    bool loggedIn() const;
    std::string getUsername() const;
    int getWins() const;
    int getLosses() const;
    int getBestChain() const;
    int getHighScore() const;

    // ---- 大廳查詢 ----
    bool fetchRooms(std::vector<RoomInfo>& rooms, std::string& message) const;
    bool fetchLeaderboard(std::vector<std::string>& ranks,
                          std::vector<std::string>& matches, std::string& message) const;

    // ---- 進入對戰（世界伺服器大廳模式）----
    void hostRoom(int targetWins);
    void joinRoom(int roomId);

    // ---- 免 Server 直接輸入 IP:Port 雙機直連對戰 ----
    void directHost(const std::string& myNickname, int listenPort, int targetWins);
    void directJoin(const std::string& myNickname, const std::string& hostIp, int hostPort);
};

#endif
