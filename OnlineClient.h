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

    // 子選單功能
    void configureServer();
    void registerWorldAccount();
    void loginWorldAccount();
    void showWorldLeaderboard() const;
    void createAndHostRoom();
    void browseAndJoinRoom();

    // UDP Hole Punching 打洞程序
    bool performUdpHolePunch(SocketHandle udpSock, int roomId, int myRole,
                             const NetEndpoint& serverEp,
                             const NetEndpoint& peerPubEp,
                             const NetEndpoint& peerLanEp,
                             NetEndpoint& lockedPeerEp,
                             bool& useServerRelay) const;

    // 線上 P2P 即時對戰主迴圈
    void runOnlineMatch(SocketHandle udpSock, int roomId, int myRole,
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

    // 進入線上世界大廳選單
    void runLobbyMenu();
};

#endif
