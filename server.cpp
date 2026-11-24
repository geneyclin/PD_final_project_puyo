#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <ctime>
#include "Platform.h"
#include "Network.h"
#include "Account.h"
#include "Utils.h"

// 世界對戰紀錄結構
struct WorldRecord {
    int roomId;
    std::string p1Name;
    std::string p2Name;
    int p1Wins;
    int p2Wins;
    int p1Chain;
    int p2Chain;
    std::string winner;
};

// 等待配對與 UDP Hole Punching 媒合房間結構
struct RoomInfo {
    int roomId;
    std::string hostUser;
    std::string guestUser;
    int targetWins;
    bool matched;
    bool reported;
    NetEndpoint hostPubEp;
    NetEndpoint hostLanEp;
    NetEndpoint guestPubEp;
    NetEndpoint guestLanEp;
    std::time_t updatedAt;
};

class WorldServer {
private:
    int port;
    SocketHandle tcpListenSock;
    SocketHandle udpSock;

    std::string accountFile;
    std::string recordFile;
    std::vector<Account> accounts;
    std::vector<WorldRecord> records;
    std::vector<RoomInfo> rooms;
    int nextRoomId;

    int findAccount(const std::string& user) const {
        for (int i = 0; i < static_cast<int>(accounts.size()); i++) {
            if (accounts[i].getUsername() == user) {
                return i;
            }
        }
        return -1;
    }

    int findRoom(int roomId) const {
        for (int i = 0; i < static_cast<int>(rooms.size()); i++) {
            if (rooms[i].roomId == roomId) {
                return i;
            }
        }
        return -1;
    }

    void loadWorldData() {
        accounts.clear();
        std::ifstream finAcc(accountFile.c_str());
        if (finAcc.is_open()) {
            std::string u, p;
            int w, l, c, s;
            while (finAcc >> u >> p >> w >> l >> c >> s) {
                accounts.push_back(Account(u, p, w, l, c, s));
            }
            finAcc.close();
        }

        records.clear();
        std::ifstream finRec(recordFile.c_str());
        if (finRec.is_open()) {
            WorldRecord r;
            while (finRec >> r.roomId >> r.p1Name >> r.p2Name >> r.p1Wins
                          >> r.p2Wins >> r.p1Chain >> r.p2Chain >> r.winner) {
                records.push_back(r);
            }
            finRec.close();
        }
    }

    void saveWorldAccounts() const {
        std::ofstream fout(accountFile.c_str());
        if (!fout.is_open()) return;
        for (int i = 0; i < static_cast<int>(accounts.size()); i++) {
            fout << accounts[i].getUsername() << " "
                 << accounts[i].getPassword() << " "
                 << accounts[i].getWins() << " "
                 << accounts[i].getLosses() << " "
                 << accounts[i].getBestChain() << " "
                 << accounts[i].getHighScore() << "\n";
        }
    }

    void saveWorldRecords() const {
        std::ofstream fout(recordFile.c_str());
        if (!fout.is_open()) return;
        for (int i = 0; i < static_cast<int>(records.size()); i++) {
            const WorldRecord& r = records[i];
            fout << r.roomId << " " << r.p1Name << " " << r.p2Name << " "
                 << r.p1Wins << " " << r.p2Wins << " "
                 << r.p1Chain << " " << r.p2Chain << " " << r.winner << "\n";
        }
    }

    void sendPeerInfoToBoth(const RoomInfo& rm) {
        std::ostringstream toHost;
        toHost << "PEER_INFO " << rm.roomId << " " << rm.guestUser << " " << rm.targetWins << " "
               << rm.guestPubEp.ip << " " << rm.guestPubEp.port << " "
               << rm.guestLanEp.ip << " " << rm.guestLanEp.port;
        netUdpSendTo(udpSock, rm.hostPubEp, toHost.str());

        std::ostringstream toGuest;
        toGuest << "PEER_INFO " << rm.roomId << " " << rm.hostUser << " " << rm.targetWins << " "
                << rm.hostPubEp.ip << " " << rm.hostPubEp.port << " "
                << rm.hostLanEp.ip << " " << rm.hostLanEp.port;
        netUdpSendTo(udpSock, rm.guestPubEp, toGuest.str());
    }

    void handleTcpClient(SocketHandle clientSock, const NetEndpoint& clientEp) {
        std::string line;
        if (!netTcpRecvLine(clientSock, line)) {
            netClose(clientSock);
            return;
        }

        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        if (cmd == "REGISTER") {
            std::string user, pass;
            iss >> user >> pass;
            if (user.length() < 3 || pass.length() < 4) {
                netTcpSendLine(clientSock, "ERR 帳號至少3字元、密碼至少4字元");
            } else if (findAccount(user) != -1) {
                netTcpSendLine(clientSock, "ERR 此世界帳號名稱已被註冊");
            } else {
                accounts.push_back(Account(user, pass));
                saveWorldAccounts();
                std::cout << "[TCP] 新玩家註冊: " << user << " (" << clientEp.ip << ")\n";
                netTcpSendLine(clientSock, "OK");
            }
        } else if (cmd == "LOGIN") {
            std::string user, pass;
            iss >> user >> pass;
            int idx = findAccount(user);
            if (idx == -1 || !accounts[idx].checkPassword(pass)) {
                netTcpSendLine(clientSock, "ERR 帳號或密碼錯誤");
            } else {
                std::ostringstream resp;
                resp << "OK " << accounts[idx].getWins() << " "
                     << accounts[idx].getLosses() << " "
                     << accounts[idx].getBestChain() << " "
                     << accounts[idx].getHighScore();
                std::cout << "[TCP] 玩家登入: " << user << " (" << clientEp.ip << ")\n";
                netTcpSendLine(clientSock, resp.str());
            }
        } else if (cmd == "LEADERBOARD") {
            std::vector<Account> sorted = accounts;
            int n = static_cast<int>(sorted.size());
            for (int i = 0; i < n - 1; i++) {
                for (int j = i + 1; j < n; j++) {
                    if (sorted[j] > sorted[i]) {
                        Account tmp = sorted[i];
                        sorted[i] = sorted[j];
                        sorted[j] = tmp;
                    }
                }
            }
            for (int i = 0; i < n && i < 15; i++) {
                std::ostringstream row;
                row << "RANK #" << (i + 1) << "  " << sorted[i];
                netTcpSendLine(clientSock, row.str());
            }
            int recCount = static_cast<int>(records.size());
            int startIdx = (recCount > 10) ? (recCount - 10) : 0;
            for (int i = startIdx; i < recCount; i++) {
                const WorldRecord& r = records[i];
                std::ostringstream row;
                row << "MATCH [" << r.p1Name << " " << r.p1Wins << ":" << r.p2Wins << " " << r.p2Name
                    << "] 勝者:" << r.winner << " | 最高連鎖(" << r.p1Name << ":" << r.p1Chain
                    << ", " << r.p2Name << ":" << r.p2Chain << ")";
                netTcpSendLine(clientSock, row.str());
            }
            netTcpSendLine(clientSock, "END");
        } else if (cmd == "CREATE_ROOM") {
            RoomInfo rm;
            rm.roomId = nextRoomId++;
            rm.guestUser = "";
            rm.targetWins = 2;
            rm.matched = false;
            rm.reported = false;
            rm.updatedAt = std::time(NULL);
            iss >> rm.hostUser >> rm.targetWins;
            rooms.push_back(rm);
            std::cout << "[ROOM] 建立房間 #" << rm.roomId << " 房主: " << rm.hostUser
                      << " (搶 " << rm.targetWins << " 勝)\n";
            netTcpSendLine(clientSock, "OK " + intToString(rm.roomId));
        } else if (cmd == "LIST_ROOMS") {
            std::time_t now = std::time(NULL);
            for (int i = 0; i < static_cast<int>(rooms.size()); i++) {
                // 只顯示尚未配對且 60 秒內有 UDP 心跳的活躍房間
                if (!rooms[i].matched && (now - rooms[i].updatedAt) < 60) {
                    std::ostringstream row;
                    row << "ROOM " << rooms[i].roomId << " "
                        << rooms[i].hostUser << " " << rooms[i].targetWins;
                    netTcpSendLine(clientSock, row.str());
                }
            }
            netTcpSendLine(clientSock, "END");
        } else if (cmd == "CLOSE_ROOM") {
            int roomId = 0;
            iss >> roomId;
            int idx = findRoom(roomId);
            if (idx != -1 && !rooms[idx].matched) {
                rooms.erase(rooms.begin() + idx);
                std::cout << "[ROOM] 房間 #" << roomId << " 已關閉\n";
            }
            netTcpSendLine(clientSock, "OK");
        } else if (cmd == "REPORT_MATCH") {
            int roomId = 0, p1Wins = 0, p2Wins = 0, p1Chain = 0, p2Chain = 0, p1Score = 0, p2Score = 0;
            std::string p1, p2;
            if (iss >> roomId >> p1 >> p2 >> p1Wins >> p2Wins >> p1Chain >> p2Chain >> p1Score >> p2Score) {
                int rIdx = findRoom(roomId);
                bool alreadyReported = false;
                if (rIdx != -1) {
                    alreadyReported = rooms[rIdx].reported;
                    rooms[rIdx].reported = true;
                }
                if (!alreadyReported) {
                    bool p1Won = (p1Wins >= p2Wins);
                    int idx1 = findAccount(p1);
                    int idx2 = findAccount(p2);
                    if (idx1 != -1) accounts[idx1].recordMatch(p1Won, p1Chain, p1Score);
                    if (idx2 != -1) accounts[idx2].recordMatch(!p1Won, p2Chain, p2Score);
                    saveWorldAccounts();

                    WorldRecord wr;
                    wr.roomId = roomId;
                    wr.p1Name = p1;
                    wr.p2Name = p2;
                    wr.p1Wins = p1Wins;
                    wr.p2Wins = p2Wins;
                    wr.p1Chain = p1Chain;
                    wr.p2Chain = p2Chain;
                    wr.winner = p1Won ? p1 : p2;
                    records.push_back(wr);
                    saveWorldRecords();

                    std::cout << "[MATCH] 房間 #" << roomId << " 完賽紀錄已寫入世界排行榜！勝者: "
                              << wr.winner << "\n";
                }
                netTcpSendLine(clientSock, "OK");
            } else {
                netTcpSendLine(clientSock, "ERR 格式錯誤");
            }
        }

        netClose(clientSock);
    }

    void handleUdpPacket() {
        NetEndpoint sender;
        std::string msg;
        while (netUdpRecvFrom(udpSock, sender, msg)) {
            std::istringstream iss(msg);
            std::string cmd;
            iss >> cmd;

            // 1. 房主註冊 UDP NAT 公網位址與區網位址
            if (cmd == "UDP_HOST") {
                int roomId = 0, lanPort = 0;
                std::string lanIp;
                iss >> roomId >> lanIp >> lanPort;
                int idx = findRoom(roomId);
                if (idx != -1) {
                    rooms[idx].hostPubEp = sender;
                    rooms[idx].hostLanEp = NetEndpoint(lanIp, lanPort);
                    rooms[idx].updatedAt = std::time(NULL);
                    if (rooms[idx].matched) {
                        sendPeerInfoToBoth(rooms[idx]);
                    } else {
                        netUdpSendTo(udpSock, sender, "WAIT");
                    }
                }
            }
            // 2. 挑戰者加入房間並觸發雙向交換 NAT 公網位址（啟動 UDP Hole Punching）
            else if (cmd == "UDP_JOIN") {
                int roomId = 0, lanPort = 0;
                std::string guestUser, lanIp;
                iss >> roomId >> guestUser >> lanIp >> lanPort;
                int idx = findRoom(roomId);
                if (idx == -1) {
                    netUdpSendTo(udpSock, sender, "ERR_NO_ROOM");
                } else if (rooms[idx].matched && rooms[idx].guestUser != guestUser) {
                    netUdpSendTo(udpSock, sender, "ERR_FULL");
                } else {
                    rooms[idx].guestUser = guestUser;
                    rooms[idx].guestPubEp = sender;
                    rooms[idx].guestLanEp = NetEndpoint(lanIp, lanPort);
                    rooms[idx].matched = true;
                    rooms[idx].updatedAt = std::time(NULL);

                    std::cout << "[UDP PUNCH] 房間 #" << roomId << " 配對成功！\n"
                              << "  Host (" << rooms[idx].hostUser << ") 公網=" << rooms[idx].hostPubEp.ip
                              << ":" << rooms[idx].hostPubEp.port << " 區網=" << rooms[idx].hostLanEp.ip
                              << ":" << rooms[idx].hostLanEp.port << "\n"
                              << "  Guest(" << rooms[idx].guestUser << ") 公網=" << rooms[idx].guestPubEp.ip
                              << ":" << rooms[idx].guestPubEp.port << " 區網=" << rooms[idx].guestLanEp.ip
                              << ":" << rooms[idx].guestLanEp.port << "\n";

                    sendPeerInfoToBoth(rooms[idx]);
                }
            }
            // 3. 對稱型 NAT 保底機制：Server UDP Relay 轉發
            else if (cmd == "RELAY") {
                int roomId = 0, fromRole = 0;
                iss >> roomId >> fromRole;
                std::string payload;
                std::getline(iss, payload);
                if (!payload.empty() && payload[0] == ' ') {
                    payload.erase(0, 1);
                }

                int idx = findRoom(roomId);
                if (idx != -1 && rooms[idx].matched) {
                    if (fromRole == 1) {
                        rooms[idx].hostPubEp = sender;
                        netUdpSendTo(udpSock, rooms[idx].guestPubEp, payload);
                    } else if (fromRole == 2) {
                        rooms[idx].guestPubEp = sender;
                        netUdpSendTo(udpSock, rooms[idx].hostPubEp, payload);
                    }
                }
            }
        }
    }

public:
    WorldServer(int listenPort)
        : port(listenPort),
          tcpListenSock(INVALID_SOCK),
          udpSock(INVALID_SOCK),
          accountFile("world_accounts.txt"),
          recordFile("world_records.txt"),
          nextRoomId(101) {}

    bool start() {
        loadWorldData();

        tcpListenSock = netCreateTcp();
        udpSock = netCreateUdp();
        if (tcpListenSock == INVALID_SOCK || udpSock == INVALID_SOCK) {
            std::cerr << "[錯誤] 無法建立 TCP/UDP Socket\n";
            return false;
        }

        if (!netBind(tcpListenSock, port) || !netTcpListen(tcpListenSock, 16)) {
            std::cerr << "[錯誤] 無法綁定 TCP Port " << port << "（請確認是否已有另一個 Server 執行中）\n";
            return false;
        }

        if (!netBind(udpSock, port)) {
            std::cerr << "[錯誤] 無法綁定 UDP Port " << port << "\n";
            return false;
        }

        netSetNonBlocking(tcpListenSock);
        netSetNonBlocking(udpSock);

        std::cout << "============================================================\n";
        std::cout << "  Puyo Puyo 世界紀錄暨 UDP Hole Punching 媒合伺服器已啟動！\n";
        std::cout << "  監聽 Port : TCP " << port << " (世界紀錄/帳號) & UDP " << port << " (NAT 打洞媒合)\n";
        std::cout << "  本機區網 IP: " << netDetectLocalIp() << "\n";
        std::cout << "  已載入世界帳號數: " << accounts.size() << " | 歷史完賽數: " << records.size() << "\n";
        std::cout << "  按 Ctrl + C 可關閉伺服器。\n";
        std::cout << "============================================================\n";

        while (true) {
            NetEndpoint clientEp;
            SocketHandle clientSock = netTcpAccept(tcpListenSock, clientEp);
            if (clientSock != INVALID_SOCK) {
                handleTcpClient(clientSock, clientEp);
            }

            handleUdpPacket();
            platformSleepMs(10);
        }

        return true;
    }
};

int main(int argc, char* argv[]) {
    platformInitConsole();
    if (!netInit()) {
        std::cerr << "Socket 初始化失敗\n";
        return 1;
    }

    int port = 5555;
    if (argc >= 2) {
        std::istringstream iss(argv[1]);
        int customPort = 0;
        if ((iss >> customPort) && customPort > 0 && customPort < 65536) {
            port = customPort;
        }
    }

    WorldServer server(port);
    server.start();

    netCleanup();
    return 0;
}
