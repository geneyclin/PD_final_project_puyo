#include "OnlineClient.h"
#include "Platform.h"
#include "Utils.h"
#include <iostream>
#include <sstream>
#include <ctime>

// 在 ASCII 畫面上顯示提示並等待玩家按鍵，返回 FTXUI 選單
static void waitToReturn() {
    std::cout << "\n請按任意鍵返回選單..." << std::flush;
    platformFlushInput();
    platformWaitKey();
}

static void sendP2pPacket(SocketHandle udpSock, int roomId, int myRole,
                          const NetEndpoint& serverEp,
                          const NetEndpoint& peerEp,
                          bool useRelay, const std::string& payload) {
    if (useRelay) {
        std::string wrapped = "RELAY " + intToString(roomId) + " " +
                              intToString(myRole) + " " + payload;
        netUdpSendTo(udpSock, serverEp, wrapped);
    } else {
        netUdpSendTo(udpSock, peerEp, payload);
    }
}

OnlineClient::OnlineClient()
    : serverIp("127.0.0.1"),
      serverPort(5555),
      loggedUser(""),
      isLoggedIn(false),
      userWins(0),
      userLosses(0),
      userBestChain(0),
      userHighScore(0) {}

bool OnlineClient::sendTcpRequest(const std::string& req, std::vector<std::string>& respLines) const {
    respLines.clear();
    SocketHandle sock = netCreateTcp();
    if (sock == INVALID_SOCK) {
        return false;
    }

    if (!netTcpConnect(sock, serverIp, serverPort)) {
        netClose(sock);
        return false;
    }

    if (!netTcpSendLine(sock, req)) {
        netClose(sock);
        return false;
    }

    std::string line;
    bool gotEnd = false;
    while (netTcpRecvLine(sock, line)) {
        if (line == "END") {
            gotEnd = true;  // 多行回應結束（例如沒有任何房間時只會收到 END）
            break;
        }
        respLines.push_back(line);
        // 單行回應指令（OK 或 ERR 開頭）直接結束讀取
        if (line.substr(0, 2) == "OK" || line.substr(0, 3) == "ERR") {
            break;
        }
    }

    netClose(sock);
    return gotEnd || !respLines.empty();
}

// =========================================================
// 伺服器設定、帳號與大廳查詢（供 FTXUI 選單呼叫，不直接輸出畫面）
// =========================================================
bool OnlineClient::setServer(const std::string& ip, const std::string& portText, std::string& message) {
    if (ip.empty() || ip.find(' ') != std::string::npos) {
        message = "伺服器 IP 不可為空或包含空白！";
        return false;
    }

    std::istringstream iss(portText);
    int p = 0;
    char extra = 0;
    if (!(iss >> p) || (iss >> extra) || p <= 0 || p >= 65536) {
        message = "Port 必須是 1 ~ 65535 之間的整數！";
        return false;
    }

    if (ip != serverIp || p != serverPort) {
        // 換伺服器時，原本的世界帳號登入狀態不再有效
        logout();
    }
    serverIp = ip;
    serverPort = p;
    message = "已設定伺服器為 " + serverIp + ":" + intToString(serverPort);
    return true;
}

std::string OnlineClient::getServerIp() const {
    return serverIp;
}

int OnlineClient::getServerPort() const {
    return serverPort;
}

bool OnlineClient::testConnection(std::string& message) const {
    std::vector<std::string> resp;
    if (!sendTcpRequest("LIST_ROOMS", resp)) {
        message = "無法連上伺服器 " + serverIp + ":" + intToString(serverPort) +
                  "，請確認 server 已啟動且 IP / Port 正確。";
        return false;
    }
    message = "已成功連上世界伺服器 " + serverIp + ":" + intToString(serverPort) + "！";
    return true;
}

bool OnlineClient::registerAccount(const std::string& user, const std::string& pass,
                                   const std::string& confirm, std::string& message) {
    if (user.length() < 3 || user.length() > 12 || !isPlainToken(user)) {
        message = "帳號須為 3~12 個英數字元，且不可包含空白或中文！";
        return false;
    }
    if (pass.length() < 4 || !isPlainToken(pass)) {
        message = "密碼至少需 4 個字元，且不可包含空白或中文！";
        return false;
    }
    if (pass != confirm) {
        message = "兩次輸入的密碼不一致！";
        return false;
    }

    std::vector<std::string> resp;
    if (!sendTcpRequest("REGISTER " + user + " " + pass, resp)) {
        message = "無法連上伺服器 " + serverIp + ":" + intToString(serverPort) + "！";
        return false;
    }
    if (resp[0] != "OK") {
        message = "伺服器拒絕：" + (resp[0].substr(0, 4) == "ERR " ? resp[0].substr(4) : resp[0]);
        return false;
    }

    loggedUser = user;
    isLoggedIn = true;
    userWins = 0;
    userLosses = 0;
    userBestChain = 0;
    userHighScore = 0;
    message = "註冊成功，已自動登入世界帳號「" + user + "」！";
    return true;
}

bool OnlineClient::login(const std::string& user, const std::string& pass, std::string& message) {
    if (!isPlainToken(user) || !isPlainToken(pass)) {
        message = "請輸入帳號與密碼（不可包含空白或中文）！";
        return false;
    }

    std::vector<std::string> resp;
    if (!sendTcpRequest("LOGIN " + user + " " + pass, resp)) {
        message = "無法連上伺服器 " + serverIp + ":" + intToString(serverPort) + "！";
        return false;
    }
    if (resp[0].substr(0, 2) != "OK") {
        message = "登入失敗：" + (resp[0].substr(0, 4) == "ERR " ? resp[0].substr(4) : resp[0]);
        return false;
    }

    std::istringstream iss(resp[0]);
    std::string okTag;
    iss >> okTag >> userWins >> userLosses >> userBestChain >> userHighScore;
    loggedUser = user;
    isLoggedIn = true;
    message = "登入成功，歡迎 " + user + "！";
    return true;
}

void OnlineClient::logout() {
    loggedUser = "";
    isLoggedIn = false;
    userWins = 0;
    userLosses = 0;
    userBestChain = 0;
    userHighScore = 0;
}

bool OnlineClient::loggedIn() const { return isLoggedIn; }
std::string OnlineClient::getUsername() const { return loggedUser; }
int OnlineClient::getWins() const { return userWins; }
int OnlineClient::getLosses() const { return userLosses; }
int OnlineClient::getBestChain() const { return userBestChain; }
int OnlineClient::getHighScore() const { return userHighScore; }

bool OnlineClient::fetchRooms(std::vector<RoomInfo>& rooms, std::string& message) const {
    rooms.clear();
    std::vector<std::string> resp;
    if (!sendTcpRequest("LIST_ROOMS", resp)) {
        message = "無法向伺服器查詢房間列表！";
        return false;
    }

    for (int i = 0; i < static_cast<int>(resp.size()); i++) {
        if (resp[i].substr(0, 5) == "ROOM ") {
            std::istringstream iss(resp[i].substr(5));
            RoomInfo info;
            info.roomId = 0;
            info.targetWins = 2;
            if (iss >> info.roomId >> info.hostName >> info.targetWins) {
                rooms.push_back(info);
            }
        }
    }

    if (rooms.empty()) {
        message = "目前沒有等待中的房間，可以自己建立一個！";
    } else {
        message = "找到 " + intToString(static_cast<int>(rooms.size())) + " 個等待中的房間。";
    }
    return true;
}

bool OnlineClient::fetchLeaderboard(std::vector<std::string>& ranks,
                                    std::vector<std::string>& matches,
                                    std::string& message) const {
    ranks.clear();
    matches.clear();
    std::vector<std::string> resp;
    if (!sendTcpRequest("LEADERBOARD", resp)) {
        message = "無法連線至世界伺服器 " + serverIp + ":" + intToString(serverPort) + "！";
        return false;
    }

    for (int i = 0; i < static_cast<int>(resp.size()); i++) {
        if (resp[i].substr(0, 5) == "RANK ") {
            ranks.push_back(resp[i].substr(5));
        } else if (resp[i].substr(0, 6) == "MATCH ") {
            matches.push_back(resp[i].substr(6));
        }
    }
    message = ranks.empty() ? "世界伺服器目前尚無玩家排行資料。" : "已更新世界排行榜。";
    return true;
}

bool OnlineClient::performUdpHolePunch(SocketHandle udpSock, int roomId, int myRole,
                                       const NetEndpoint& serverEp,
                                       const NetEndpoint& peerPubEp,
                                       const NetEndpoint& peerLanEp,
                                       NetEndpoint& lockedPeerEp,
                                       bool& useServerRelay) const {
    useServerRelay = false;
    lockedPeerEp = peerPubEp;

    std::cout << "\n[UDP Hole Punching] 開始雙向 NAT 打洞...\n";
    std::cout << "  -> 目標公網端點: " << peerPubEp.ip << ":" << peerPubEp.port << "\n";
    std::cout << "  -> 目標區網端點: " << peerLanEp.ip << ":" << peerLanEp.port << "\n";

    bool receivedFromPeer = false;
    bool receivedAck = false;

    // 持續 3.5 秒（35 次 * 100ms）同時對公網與區網端點發送 PUNCH 打洞封包
    for (int attempt = 0; attempt < 35; attempt++) {
        std::string punchMsg = "PUNCH " + intToString(roomId) + " " + loggedUser;
        netUdpSendTo(udpSock, peerPubEp, punchMsg);
        if (!(peerLanEp == peerPubEp) && peerLanEp.port > 0) {
            netUdpSendTo(udpSock, peerLanEp, punchMsg);
        }
        // 若對手與伺服器在同一台電腦 (127.0.0.1)，同時嘗試本機迴路位址
        if (serverEp.ip == "127.0.0.1") {
            netUdpSendTo(udpSock, NetEndpoint("127.0.0.1", peerLanEp.port), punchMsg);
        }

        if (receivedFromPeer) {
            netUdpSendTo(udpSock, lockedPeerEp, "PUNCH_ACK " + intToString(roomId));
        }

        NetEndpoint sender;
        std::string pkt;
        while (netUdpRecvFrom(udpSock, sender, pkt)) {
            std::istringstream iss(pkt);
            std::string tag;
            int pktRoom = 0;
            iss >> tag >> pktRoom;
            if (pktRoom != roomId) {
                continue;
            }

            if (tag == "PUNCH") {
                lockedPeerEp = sender;
                receivedFromPeer = true;
                netUdpSendTo(udpSock, lockedPeerEp, "PUNCH_ACK " + intToString(roomId));
            } else if (tag == "PUNCH_ACK") {
                lockedPeerEp = sender;
                receivedFromPeer = true;
                receivedAck = true;
                netUdpSendTo(udpSock, lockedPeerEp, "PUNCH_ACK " + intToString(roomId));
            }
        }

        if (receivedFromPeer && receivedAck) {
            // 多補送兩次 ACK 確保對方也順利完成握手
            for (int k = 0; k < 2; k++) {
                netUdpSendTo(udpSock, lockedPeerEp, "PUNCH_ACK " + intToString(roomId));
                platformSleepMs(40);
            }
            std::cout << "\033[92m[P2P 直連成功] UDP Hole Punching 完成！直連通道: "
                      << lockedPeerEp.ip << ":" << lockedPeerEp.port << "\033[0m\n";
            platformSleepMs(700);
            return true;
        }

        platformSleepMs(100);
    }

    // 對稱型 NAT 無法直連時，自動啟用 Server UDP Relay 保底
    (void)myRole;
    useServerRelay = true;
    std::cout << "\033[93m[NAT 保底啟動] 偵測到嚴格對稱型 NAT，已自動切換為 Server UDP Relay 轉發模式！\033[0m\n";
    platformSleepMs(800);
    return true;
}

void OnlineClient::hostRoom(int targetWins) {
    platformClearScreen();
    std::cout << "====================================================\n";
    std::cout << "             建立線上對戰房間 (Host)\n";
    std::cout << "====================================================\n";
    targetWins = clampValue(targetWins, 1, 5);

    std::vector<std::string> resp;
    if (!sendTcpRequest("CREATE_ROOM " + loggedUser + " " + intToString(targetWins), resp) ||
        resp[0].substr(0, 2) != "OK") {
        std::cout << "\n\033[91m[錯誤] 無法在世界伺服器建立房間！\033[0m\n";
        waitToReturn();
        return;
    }

    int roomId = 0;
    {
        std::istringstream iss(resp[0]);
        std::string ok;
        iss >> ok >> roomId;
    }

    // 建立並綁定本機非阻塞 UDP Socket（供 Rendezvous 註冊與後續 P2P 直連共用同一個 Port！）
    SocketHandle udpSock = netCreateUdp();
    netBind(udpSock, 0);
    netSetNonBlocking(udpSock);

    int localPort = netGetBoundPort(udpSock);
    std::string localIp = netDetectLocalIp();
    NetEndpoint serverEp(serverIp, serverPort);

    std::cout << "\n\033[92m[開房成功] 房間編號 #" << roomId << "（搶 " << targetWins << " 勝）\033[0m\n";
    std::cout << "  本機 UDP Socket 綁定於 " << localIp << ":" << localPort << "\n";
    std::cout << "  正在向伺服器發送 UDP 心跳並等待挑戰者加入（按 ESC 可取消關房）...\n";

    platformEnterRawInput();
    std::string opponentName = "";
    NetEndpoint peerPubEp, peerLanEp;
    bool matched = false;
    int tick = 0;

    while (!matched) {
        int key = platformPollKey();
        if (key == KEY_ESC) {
            platformLeaveRawInput();
            std::vector<std::string> dummy;
            sendTcpRequest("CLOSE_ROOM " + intToString(roomId), dummy);
            netClose(udpSock);
            platformClearScreen();
            return;
        }

        if (tick % 8 == 0) {
            std::string hb = "UDP_HOST " + intToString(roomId) + " " +
                             localIp + " " + intToString(localPort);
            netUdpSendTo(udpSock, serverEp, hb);
        }

        NetEndpoint sender;
        std::string pkt;
        while (netUdpRecvFrom(udpSock, sender, pkt)) {
            std::istringstream iss(pkt);
            std::string cmd;
            iss >> cmd;
            if (cmd == "PEER_INFO") {
                int rId = 0, tWins = 2;
                iss >> rId >> opponentName >> tWins
                    >> peerPubEp.ip >> peerPubEp.port
                    >> peerLanEp.ip >> peerLanEp.port;
                if (rId == roomId) {
                    matched = true;
                    break;
                }
            }
        }

        tick++;
        platformSleepMs(50);
    }
    platformLeaveRawInput();

    std::cout << "\n\033[96m[配對成功] 挑戰者「" << opponentName << "」已加入房間！\033[0m\n";

    NetEndpoint lockedPeerEp;
    bool useRelay = false;
    performUdpHolePunch(udpSock, roomId, 1, serverEp, peerPubEp, peerLanEp, lockedPeerEp, useRelay);

    runOnlineMatch(udpSock, roomId, 1, loggedUser, opponentName, targetWins, serverEp, lockedPeerEp, useRelay);
    netClose(udpSock);
    platformClearScreen();
}

void OnlineClient::joinRoom(int roomId) {
    platformClearScreen();
    std::cout << "====================================================\n";
    std::cout << "             加入線上對戰房間 #" << roomId << " (Join)\n";
    std::cout << "====================================================\n";

    SocketHandle udpSock = netCreateUdp();
    netBind(udpSock, 0);
    netSetNonBlocking(udpSock);

    int localPort = netGetBoundPort(udpSock);
    std::string localIp = netDetectLocalIp();
    NetEndpoint serverEp(serverIp, serverPort);

    std::cout << "\n正在向伺服器請求加入房間 #" << roomId << " 並交換 NAT 端點...\n";

    std::string hostName = "";
    int targetWins = 2;
    NetEndpoint peerPubEp, peerLanEp;
    bool gotPeerInfo = false;

    for (int i = 0; i < 30 && !gotPeerInfo; i++) {
        std::string joinPkt = "UDP_JOIN " + intToString(roomId) + " " + loggedUser + " " +
                              localIp + " " + intToString(localPort);
        netUdpSendTo(udpSock, serverEp, joinPkt);

        platformSleepMs(120);

        NetEndpoint sender;
        std::string pkt;
        while (netUdpRecvFrom(udpSock, sender, pkt)) {
            if (pkt == "ERR_NO_ROOM" || pkt == "ERR_FULL") {
                std::cout << "\033[91m[加入失敗] 房間不存在或已滿員 (" << pkt << ")！\033[0m\n";
                netClose(udpSock);
                waitToReturn();
                return;
            }
            std::istringstream iss(pkt);
            std::string cmd;
            iss >> cmd;
            if (cmd == "PEER_INFO") {
                int rId = 0;
                iss >> rId >> hostName >> targetWins
                    >> peerPubEp.ip >> peerPubEp.port
                    >> peerLanEp.ip >> peerLanEp.port;
                if (rId == roomId) {
                    if (hostName == loggedUser) {
                        std::cout << "\033[91m[錯誤] 不能使用同一個帳號自己跟自己對戰！\033[0m\n";
                        netClose(udpSock);
                        waitToReturn();
                        return;
                    }
                    gotPeerInfo = true;
                    break;
                }
            }
        }
    }

    if (!gotPeerInfo) {
        std::cout << "\033[91m[逾時] 未收到伺服器的 UDP 媒合回應，請確認防火牆設定。\033[0m\n";
        netClose(udpSock);
        waitToReturn();
        return;
    }

    std::cout << "\033[96m[媒合成功] 對手房主：「" << hostName << "」（搶 " << targetWins << " 勝）\033[0m\n";

    NetEndpoint lockedPeerEp;
    bool useRelay = false;
    performUdpHolePunch(udpSock, roomId, 2, serverEp, peerPubEp, peerLanEp, lockedPeerEp, useRelay);

    runOnlineMatch(udpSock, roomId, 2, loggedUser, hostName, targetWins, serverEp, lockedPeerEp, useRelay);
    netClose(udpSock);
    platformClearScreen();
}

void OnlineClient::directHost(const std::string& myNickname, int listenPort, int targetWins) {
    platformClearScreen();
    std::cout << "============================================================\n";
    std::cout << "          免 Server 雙機 IP 直連 — 建立等待 (Host)\n";
    std::cout << "============================================================\n";

    SocketHandle udpSock = netCreateUdp();
    if (udpSock == INVALID_SOCK || !netBind(udpSock, listenPort)) {
        std::cout << "\033[91m[錯誤] 無法綁定 UDP Port " << listenPort
                  << "（可能已被其他程式或 server.exe 佔用，請改用其他 Port 如 6000）！\033[0m\n";
        netClose(udpSock);
        waitToReturn();
        return;
    }
    netSetNonBlocking(udpSock);

    std::string localIp = netDetectLocalIp();
    std::cout << "  你的暱稱    : " << myNickname << "\n";
    std::cout << "  本機區網 IP : \033[92m" << localIp << "\033[0m\n";
    std::cout << "  監聽 Port   : \033[92m" << listenPort << "\033[0m\n";
    std::cout << "  對戰賽制    : 搶 " << targetWins << " 勝制\n";
    std::cout << "------------------------------------------------------------\n";
    std::cout << "  -> 同 Wi-Fi / 手機熱點 / Tailscale：請對方填入上方「本機區網 IP」與 Port\n";
    std::cout << "  -> 跨外網直連：請給對方你的「公網 IP」，並確認路由器已轉發 UDP " << listenPort << "\n";
    std::cout << "\n正在等待對手連入（按 ESC 可隨時取消返回選單）...\n";

    platformEnterRawInput();
    platformFlushInput();

    NetEndpoint peerEp;
    std::string guestName = "";
    bool connected = false;

    while (!connected) {
        int key = platformPollKey();
        if (key == KEY_ESC) {
            platformLeaveRawInput();
            netClose(udpSock);
            platformClearScreen();
            return;
        }

        NetEndpoint sender;
        std::string pkt;
        while (netUdpRecvFrom(udpSock, sender, pkt)) {
            std::istringstream iss(pkt);
            std::string cmd;
            iss >> cmd;
            if (cmd == "DIRECT_JOIN") {
                iss >> guestName;
                if (guestName.empty()) {
                    guestName = "Player2";
                }
                peerEp = sender;
                connected = true;
                break;
            }
        }
        platformSleepMs(50);
    }

    // 回覆確認封包並完成三向握手，確保雙方同時進入第一局
    std::string acceptMsg = "DIRECT_ACCEPT " + myNickname + " " + intToString(targetWins);
    for (int t = 0; t < 25; t++) {
        if (t % 4 == 0) {
            netUdpSendTo(udpSock, peerEp, acceptMsg);
        }
        NetEndpoint sender;
        std::string pkt;
        bool gotAck = false;
        while (netUdpRecvFrom(udpSock, sender, pkt)) {
            if (pkt.substr(0, 10) == "DIRECT_ACK") {
                gotAck = true;
                break;
            }
            if (pkt.substr(0, 11) == "DIRECT_JOIN") {
                netUdpSendTo(udpSock, peerEp, acceptMsg);
            }
        }
        if (gotAck) {
            break;
        }
        platformSleepMs(40);
    }
    platformLeaveRawInput();

    std::cout << "\n\033[92m[直連成功] 對手「" << guestName << "」(" << peerEp.ip << ":"
              << peerEp.port << ") 已連入，即將開始對戰！\033[0m\n";
    platformSleepMs(600);

    runOnlineMatch(udpSock, 0, 1, myNickname, guestName, targetWins, NetEndpoint(), peerEp, false);
    netClose(udpSock);
    platformClearScreen();
}

void OnlineClient::directJoin(const std::string& myNickname, const std::string& hostIp, int hostPort) {
    platformClearScreen();
    std::cout << "============================================================\n";
    std::cout << "          免 Server 雙機 IP 直連 — 連線加入 (Join)\n";
    std::cout << "============================================================\n";
    std::cout << "  你的暱稱 : " << myNickname << "\n";
    std::cout << "  目標房主 : " << hostIp << ":" << hostPort << "\n";
    std::cout << "\n正在發送 UDP 直連請求（按 ESC 可取消）...\n";

    SocketHandle udpSock = netCreateUdp();
    if (udpSock == INVALID_SOCK || !netBind(udpSock, 0)) {
        std::cout << "\033[91m[錯誤] 無法建立本機 UDP Socket！\033[0m\n";
        netClose(udpSock);
        waitToReturn();
        return;
    }
    netSetNonBlocking(udpSock);

    NetEndpoint targetEp(hostIp, hostPort);
    NetEndpoint lockedHostEp = targetEp;
    std::string hostName = "Host";
    int targetWins = 2;
    bool accepted = false;

    platformEnterRawInput();
    platformFlushInput();

    for (int tick = 0; tick < 160 && !accepted; tick++) {
        int key = platformPollKey();
        if (key == KEY_ESC) {
            platformLeaveRawInput();
            netClose(udpSock);
            platformClearScreen();
            return;
        }

        if (tick % 4 == 0) {
            netUdpSendTo(udpSock, targetEp, "DIRECT_JOIN " + myNickname);
        }

        NetEndpoint sender;
        std::string pkt;
        while (netUdpRecvFrom(udpSock, sender, pkt)) {
            std::istringstream iss(pkt);
            std::string cmd;
            iss >> cmd;
            if (cmd == "DIRECT_ACCEPT") {
                iss >> hostName >> targetWins;
                if (targetWins < 1 || targetWins > 9) {
                    targetWins = 2;
                }
                lockedHostEp = sender;
                accepted = true;
                break;
            }
        }
        platformSleepMs(50);
    }
    platformLeaveRawInput();

    if (!accepted) {
        std::cout << "\n\033[91m[連線逾時] 無法連上 " << hostIp << ":" << hostPort
                  << "！請確認房主已按下「建立直連等待」、IP/Port 正確且防火牆已允許。\033[0m\n";
        netClose(udpSock);
        waitToReturn();
        return;
    }

    for (int k = 0; k < 3; k++) {
        netUdpSendTo(udpSock, lockedHostEp, "DIRECT_ACK");
        platformSleepMs(35);
    }

    std::cout << "\n\033[92m[直連成功] 已連上房主「" << hostName << "」（搶 "
              << targetWins << " 勝），即將開始對戰！\033[0m\n";
    platformSleepMs(500);

    runOnlineMatch(udpSock, 0, 2, myNickname, hostName, targetWins, NetEndpoint(), lockedHostEp, false);
    netClose(udpSock);
    platformClearScreen();
}

void OnlineClient::renderOnlineBattleFrame(const Player& me, const Player& peer,
                                           int roundNumber, int targetWins,
                                           const std::string& connTag) const {
    const int PANEL_W = 34;
    const int LINE_W  = 74;
    std::string out = "";

    out += padRight("========================================================================", LINE_W) + "\n";
    std::string title = "  線上 P2P 對戰 [" + connTag + "] | 第 " + intToString(roundNumber) +
                        " 局 (搶 " + intToString(targetWins) + " 勝)";
    out += padRight(title, LINE_W) + "\n";
    out += padRight("========================================================================", LINE_W) + "\n";

    std::string p1Header = " [我方] " + me.getName() +
                           "  勝:" + intToString(me.getWins()) +
                           " (HP:" + intToString(me.getHealth()) + ")";
    std::string p2Header = " [對手] " + peer.getName() +
                           "  勝:" + intToString(peer.getWins()) +
                           " (HP:" + intToString(peer.getHealth()) + ")";
    out += padRight(p1Header, PANEL_W) + " | " + padRight(p2Header, PANEL_W) + "\n";

    std::string p1Stat = " 分數: " + intToString(me.getScore()) +
                         "   最高連鎖: " + intToString(me.getMaxChain());
    std::string p2Stat = " 分數: " + intToString(peer.getScore()) +
                         "   最高連鎖: " + intToString(peer.getMaxChain());
    out += padRight(p1Stat, PANEL_W) + " | " + padRight(p2Stat, PANEL_W) + "\n";

    std::string p1Warn = " 預告干擾: \033[91m" + intToString(me.getPendingNuisance()) + "\033[0m";
    std::string p2Warn = " 預告干擾: \033[91m" + intToString(peer.getPendingNuisance()) + "\033[0m";
    out += padRight(p1Warn, PANEL_W) + " | " + padRight(p2Warn, PANEL_W) + "\n";

    std::string borderLine = padRight("  +------------------+", PANEL_W);
    out += borderLine + " | " + borderLine + "\n";

    for (int r = 1; r < BOARD_ROWS; r++) {
        const Player* pairPtrs[2] = {&me, &peer};
        std::string rowSides[2];
        for (int s = 0; s < 2; s++) {
            const Player& p = *pairPtrs[s];
            std::string line = "  |";
            for (int c = 0; c < BOARD_COLS; c++) {
                line += p.renderCell(r, c);
            }
            line += "| ";
            if (r == 1)      line += " NEXT ";
            else if (r == 2) line += "+-----+";
            else if (r == 3) line += "| " + formatPuyoCell(p.getNext1Child(), false) + " |";
            else if (r == 4) line += "| " + formatPuyoCell(p.getNext1Axis(), false) + " |";
            else if (r == 5) line += "+-----+";
            else if (r == 6) line += " NEXT2";
            else if (r == 7) line += "+-----+";
            else if (r == 8) line += "| " + formatPuyoCell(p.getNext2Child(), false) + " |";
            else if (r == 9) line += "| " + formatPuyoCell(p.getNext2Axis(), false) + " |";
            else if (r == 10) line += "+-----+";
            else if (r == 11 && p.getCurrentChain() > 0) {
                line += "\033[93m" + intToString(p.getCurrentChain()) + " CHAIN!\033[0m";
            }
            rowSides[s] = padRight(line, PANEL_W);
        }
        out += rowSides[0] + " | " + rowSides[1] + "\n";
    }

    out += borderLine + " | " + borderLine + "\n";

    std::string p1Msg = " \033[93m" + me.getStatusText() + "\033[0m";
    std::string p2Msg = " \033[93m" + peer.getStatusText() + "\033[0m";
    out += padRight(p1Msg, PANEL_W) + " | " + padRight(p2Msg, PANEL_W) + "\n";

    out += padRight("------------------------------------------------------------------------", LINE_W) + "\n";
    out += padRight(" 操作: [A/D 或 ←/→]移動  [W/E/↑/L]順旋  [Q/K]逆旋  [S/↓]加速落下 | [ESC]離開", LINE_W) + "\n";

    platformMoveCursorHome();
    std::cout << out << std::flush;
}

void OnlineClient::runOnlineMatch(SocketHandle udpSock, int roomId, int myRole,
                                  const std::string& myPlayerName,
                                  const std::string& opponentName, int targetWins,
                                  const NetEndpoint& serverEp,
                                  const NetEndpoint& lockedPeerEp,
                                  bool useServerRelay) {
    Player me(myPlayerName, targetWins);
    Player peer(opponentName, targetWins);
    Player attackSink("Sink", 999); // 多型攔截本機抵銷後剩餘要送給遠端對手的攻擊量

    me.resetForMatch(targetWins);
    peer.resetForMatch(targetWins);
    peer.setRemoteMirrorMode(true);

    std::string connTag = useServerRelay ? "UDP-Relay" : ("UDP-P2P " + lockedPeerEp.ip);

    std::vector<ReliableUdpEvent> outEvents;
    std::vector<int> processedPeerSeqs;
    int nextOutSeq = 1;
    int snapSeq = 1;
    int lastPeerSnapSeq = 0;

    int roundNumber = 1;
    unsigned int currentRoundSeed = 0;
    int seedReadyForRound = 0;
    bool peerQuit = false;

    platformSetCursorVisible(false);

    while (me.getWins() < targetWins && peer.getWins() < targetWins && !peerQuit) {
        // 房主 (myRole == 1) 產生本局共用種子並透過可靠 UDP 事件傳給對手
        if (myRole == 1) {
            currentRoundSeed = static_cast<unsigned int>(std::time(NULL)) +
                               static_cast<unsigned int>(roundNumber * 7919);
            seedReadyForRound = roundNumber;

            ReliableUdpEvent ev;
            ev.seq = nextOutSeq++;
            ev.body = "SEED " + intToString(roundNumber) + " " + intToString(static_cast<int>(currentRoundSeed & 0x7FFFFFFFu));
            currentRoundSeed = currentRoundSeed & 0x7FFFFFFFu;
            ev.ticksUntilResend = 0;
            outEvents.push_back(ev);
        }

        // 雙方同步等待取得該局的隨機種子
        int waitTicks = 0;
        while (seedReadyForRound < roundNumber && !peerQuit) {
            for (int i = 0; i < static_cast<int>(outEvents.size()); i++) {
                if (outEvents[i].ticksUntilResend <= 0) {
                    sendP2pPacket(udpSock, roomId, myRole, serverEp, lockedPeerEp, useServerRelay,
                                  "EVT " + intToString(outEvents[i].seq) + " " + outEvents[i].body);
                    outEvents[i].ticksUntilResend = 3;
                } else {
                    outEvents[i].ticksUntilResend--;
                }
            }

            NetEndpoint sender;
            std::string pkt;
            while (netUdpRecvFrom(udpSock, sender, pkt)) {
                std::istringstream iss(pkt);
                std::string hdr;
                iss >> hdr;
                if (hdr == "ACK") {
                    int ackSeq = 0;
                    iss >> ackSeq;
                    for (int i = 0; i < static_cast<int>(outEvents.size()); i++) {
                        if (outEvents[i].seq == ackSeq) {
                            outEvents.erase(outEvents.begin() + i);
                            break;
                        }
                    }
                } else if (hdr == "EVT") {
                    int pSeq = 0;
                    std::string type;
                    iss >> pSeq >> type;
                    sendP2pPacket(udpSock, roomId, myRole, serverEp, lockedPeerEp, useServerRelay,
                                  "ACK " + intToString(pSeq));

                    bool seen = false;
                    for (int i = 0; i < static_cast<int>(processedPeerSeqs.size()); i++) {
                        if (processedPeerSeqs[i] == pSeq) { seen = true; break; }
                    }
                    if (!seen) {
                        processedPeerSeqs.push_back(pSeq);
                        if (type == "SEED") {
                            int rNum = 0, rSeed = 0;
                            iss >> rNum >> rSeed;
                            if (rNum == roundNumber) {
                                currentRoundSeed = static_cast<unsigned int>(rSeed);
                                seedReadyForRound = roundNumber;
                            }
                        } else if (type == "QUIT") {
                            peerQuit = true;
                        }
                    }
                }
            }

            waitTicks++;
            if (waitTicks > 200) { // 超過 9 秒對手斷線
                peerQuit = true;
                break;
            }
            platformSleepMs(45);
        }

        if (peerQuit) break;

        me.resetForRound(currentRoundSeed);
        peer.resetForRound(currentRoundSeed);
        peer.setRemoteMirrorMode(true);
        attackSink.clearPendingNuisance();

        bool peerToppedOutThisRound = false;
        int peerRoundFinalScore = 0;
        bool sentMyTopOut = false;

        platformClearScreen();
        platformEnterRawInput();
        platformFlushInput();

        while (!me.isToppedOut() && !peerToppedOutThisRound && !peerQuit) {
            // 1. 讀取本機鍵盤操作（同時支援 WASD 與方向鍵操作我方盤面）
            bool softDropped = false;
            while (true) {
                int key = platformPollKey();
                if (key == KEY_NONE) break;
                if (key == KEY_ESC) {
                    sendP2pPacket(udpSock, roomId, myRole, serverEp, lockedPeerEp, useServerRelay,
                                  "EVT " + intToString(nextOutSeq++) + " QUIT");
                    platformLeaveRawInput();
                    platformSetCursorVisible(true);
                    return;
                }
                if (key == 'a' || key == 'A' || key == KEY_LEFT) {
                    me.moveLeft();
                } else if (key == 'd' || key == 'D' || key == KEY_RIGHT) {
                    me.moveRight();
                } else if (key == 's' || key == 'S' || key == KEY_DOWN) {
                    if (!softDropped) {
                        me.softDrop();
                        softDropped = true;
                    }
                } else if (key == 'w' || key == 'W' || key == 'e' || key == 'E' ||
                           key == KEY_UP || key == 'l' || key == 'L' || key == '.') {
                    me.rotateCW();
                } else if (key == 'q' || key == 'Q' || key == 'k' || key == 'K' || key == ',') {
                    me.rotateCCW();
                }
            }

            if (!softDropped && (platformIsSoftDropHeld(1) || platformIsSoftDropHeld(2))) {
                me.softDrop();
            }

            // 2. 更新本機盤面邏輯；若產生外送干擾氣泡，封裝為可靠 UDP 事件寄給對手
            bool peerChaining = (peer.getCurrentChain() > 0);
            me.updateTick(attackSink, peerChaining);

            if (attackSink.getPendingNuisance() > 0) {
                int amt = attackSink.getPendingNuisance();
                attackSink.clearPendingNuisance();

                ReliableUdpEvent ev;
                ev.seq = nextOutSeq++;
                ev.body = "GARBAGE " + intToString(roundNumber) + " " + intToString(amt);
                ev.ticksUntilResend = 0;
                outEvents.push_back(ev);
            }

            if (me.isToppedOut() && !sentMyTopOut) {
                sentMyTopOut = true;
                ReliableUdpEvent ev;
                ev.seq = nextOutSeq++;
                ev.body = "TOPOUT " + intToString(roundNumber) + " " + intToString(me.getScore());
                ev.ticksUntilResend = 0;
                outEvents.push_back(ev);
            }

            // 3. 發送可靠重傳事件與本幀盤面快照 (SNAP)
            for (int i = 0; i < static_cast<int>(outEvents.size()); i++) {
                if (outEvents[i].ticksUntilResend <= 0) {
                    sendP2pPacket(udpSock, roomId, myRole, serverEp, lockedPeerEp, useServerRelay,
                                  "EVT " + intToString(outEvents[i].seq) + " " + outEvents[i].body);
                    outEvents[i].ticksUntilResend = 3;
                } else {
                    outEvents[i].ticksUntilResend--;
                }
            }

            sendP2pPacket(udpSock, roomId, myRole, serverEp, lockedPeerEp, useServerRelay,
                          "SNAP " + intToString(snapSeq++) + " " + me.serializeSnapshot());

            // 4. 接收對手的 UDP 封包（快照、干擾氣泡攻擊、ACK、敗北通知）
            NetEndpoint sender;
            std::string pkt;
            while (netUdpRecvFrom(udpSock, sender, pkt)) {
                std::istringstream iss(pkt);
                std::string hdr;
                iss >> hdr;

                if (hdr == "SNAP") {
                    int sSeq = 0;
                    iss >> sSeq;
                    if (sSeq > lastPeerSnapSeq) {
                        lastPeerSnapSeq = sSeq;
                        std::string rest;
                        std::getline(iss, rest);
                        peer.applyRemoteSnapshot(rest);
                    }
                } else if (hdr == "ACK") {
                    int ackSeq = 0;
                    iss >> ackSeq;
                    for (int i = 0; i < static_cast<int>(outEvents.size()); i++) {
                        if (outEvents[i].seq == ackSeq) {
                            outEvents.erase(outEvents.begin() + i);
                            break;
                        }
                    }
                } else if (hdr == "EVT") {
                    int pSeq = 0;
                    std::string type;
                    iss >> pSeq >> type;
                    sendP2pPacket(udpSock, roomId, myRole, serverEp, lockedPeerEp, useServerRelay,
                                  "ACK " + intToString(pSeq));

                    bool seen = false;
                    for (int i = 0; i < static_cast<int>(processedPeerSeqs.size()); i++) {
                        if (processedPeerSeqs[i] == pSeq) { seen = true; break; }
                    }
                    if (!seen) {
                        processedPeerSeqs.push_back(pSeq);
                        if (type == "GARBAGE") {
                            int rNum = 0, amt = 0;
                            iss >> rNum >> amt;
                            if (rNum == roundNumber && amt > 0) {
                                me.addPendingNuisance(amt);
                                me.setCustomStatus("收到對手干擾 +" + intToString(amt) + "!", 20);
                            }
                        } else if (type == "TOPOUT") {
                            int rNum = 0;
                            iss >> rNum >> peerRoundFinalScore;
                            if (rNum == roundNumber) {
                                peerToppedOutThisRound = true;
                            }
                        } else if (type == "SEED") {
                            int rNum = 0, rSeed = 0;
                            iss >> rNum >> rSeed;
                            if (rNum == roundNumber + 1) {
                                currentRoundSeed = static_cast<unsigned int>(rSeed);
                                seedReadyForRound = rNum;
                            }
                        } else if (type == "QUIT") {
                            peerQuit = true;
                        }
                    }
                }
            }

            renderOnlineBattleFrame(me, peer, roundNumber, targetWins, connTag);
            platformSleepMs(45);
        }

        // 若本機剛觸發 TOPOUT，多送幾次確保對手立刻收到
        if (me.isToppedOut()) {
            for (int k = 0; k < 5; k++) {
                for (int i = 0; i < static_cast<int>(outEvents.size()); i++) {
                    sendP2pPacket(udpSock, roomId, myRole, serverEp, lockedPeerEp, useServerRelay,
                                  "EVT " + intToString(outEvents[i].seq) + " " + outEvents[i].body);
                }
                sendP2pPacket(udpSock, roomId, myRole, serverEp, lockedPeerEp, useServerRelay,
                              "SNAP " + intToString(snapSeq++) + " " + me.serializeSnapshot());
                platformSleepMs(40);
            }
        }

        platformLeaveRawInput();

        if (peerQuit) {
            std::cout << "\n\033[93m[通知] 對手已離開對戰房間！\033[0m\n";
            break;
        }

        bool iWonRound = false;
        if (me.isToppedOut() && peerToppedOutThisRound) {
            iWonRound = (me.getScore() >= peerRoundFinalScore);
        } else if (peerToppedOutThisRound) {
            iWonRound = true;
        }

        if (iWonRound) {
            me.addWin();
            peer.loseHealth(1);
        } else {
            peer.addWin();
            me.loseHealth(1);
        }

        renderOnlineBattleFrame(me, peer, roundNumber, targetWins, connTag);
        std::cout << "\n========================================================================\n";
        std::cout << "  第 " << roundNumber << " 局結束！"
                  << (iWonRound ? "\033[92m你贏下了這一局！\033[0m" : "\033[91m對手贏下了這一局！\033[0m")
                  << " 目前比數 [" << me.getWins() << " : " << peer.getWins() << "]\n";
        std::cout << "========================================================================\n";

        if (me.getWins() < targetWins && peer.getWins() < targetWins) {
            std::cout << "  1.5 秒後自動進入下一局..." << std::flush;
            platformSleepMs(1500);
        }
        roundNumber++;
    }

    if (!peerQuit && (me.getWins() >= targetWins || peer.getWins() >= targetWins)) {
        bool iWonMatch = (me.getWins() > peer.getWins());
        if (roomId > 0) {
            // 世界伺服器大廳模式：完賽後自動透過 TCP 回報戰績
            std::string hostUser = (myRole == 1) ? me.getName() : peer.getName();
            std::string guestUser = (myRole == 1) ? peer.getName() : me.getName();
            int hostWins = (myRole == 1) ? me.getWins() : peer.getWins();
            int guestWins = (myRole == 1) ? peer.getWins() : me.getWins();
            int hostChain = (myRole == 1) ? me.getMaxChain() : peer.getMaxChain();
            int guestChain = (myRole == 1) ? peer.getMaxChain() : me.getMaxChain();
            int hostScore = (myRole == 1) ? me.getBestRoundScore() : peer.getBestRoundScore();
            int guestScore = (myRole == 1) ? peer.getBestRoundScore() : me.getBestRoundScore();

            std::ostringstream rep;
            rep << "REPORT_MATCH " << roomId << " " << hostUser << " " << guestUser << " "
                << hostWins << " " << guestWins << " "
                << hostChain << " " << guestChain << " "
                << hostScore << " " << guestScore;

            std::vector<std::string> resp;
            sendTcpRequest(rep.str(), resp);

            if (iWonMatch) userWins++; else userLosses++;
            userBestChain = getMax(userBestChain, me.getMaxChain());
            userHighScore = getMax(userHighScore, me.getBestRoundScore());

            std::cout << "\n  *** 線上 P2P 比賽結束！最終勝者："
                      << (iWonMatch ? me.getName() : peer.getName()) << " ！ ***\n";
            std::cout << "  戰績已同步上傳至世界伺服器排行榜！\n";
        } else {
            std::cout << "\n  *** IP 直連對戰結束！最終勝者："
                      << (iWonMatch ? me.getName() : peer.getName()) << " ！ ***\n";
        }
    }

    std::cout << "  請按 Enter 鍵返回選單..." << std::flush;
    while (true) {
        int k = platformWaitKey();
        if (k == KEY_ENTER || k == KEY_ESC || k == ' ') break;
    }
    platformSetCursorVisible(true);
}
