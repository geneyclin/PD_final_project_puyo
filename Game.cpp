#include "Game.h"
#include "Platform.h"
#include "Utils.h"
#include "MenuUI.h"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <ctime>
#include <cstdlib>

std::ostream& operator<<(std::ostream& os, const MatchRecord& rec) {
    os << "[" << rec.p1Name << " " << rec.p1Wins << " : "
       << rec.p2Wins << " " << rec.p2Name << "] "
       << "勝者: " << rec.winnerName
       << " | 最高連鎖 (" << rec.p1Name << ":" << rec.p1MaxChain
       << ", " << rec.p2Name << ":" << rec.p2MaxChain << ")";
    return os;
}

Game::Game()
    : player1("Guest1", 2),
      player2("Guest2", 2),
      targetWins(2),
      accountFile("accounts.txt"),
      loggedInP1(-1),
      loggedInP2(-1),
      recordFile("records.txt") {
    combatants[0] = &player1;
    combatants[1] = &player2;
    loadAccounts();
    loadRecords();
}

void Game::clearScreen() const {
    platformClearScreen();
}

void Game::moveCursorHome() const {
    platformMoveCursorHome();
}

void Game::setCursorVisible(bool visible) const {
    platformSetCursorVisible(visible);
}

int Game::findAccountIndex(const std::string& username) const {
    for (int i = 0; i < static_cast<int>(accounts.size()); i++) {
        if (accounts[i].getUsername() == username) {
            return i;
        }
    }
    return -1;
}

std::string Game::formatNuisanceIcons(int count) const {
    if (count <= 0) {
        return "\033[90m無 (0)\033[0m";
    }

    std::string icons = "\033[91m" + intToString(count) + " [";
    int rem = count;
    int symbolCount = 0;

    while (rem >= 30 && symbolCount < 6) {
        icons += "#";
        rem -= 30;
        symbolCount++;
    }
    while (rem >= 6 && symbolCount < 6) {
        icons += "O";
        rem -= 6;
        symbolCount++;
    }
    while (rem >= 1 && symbolCount < 6) {
        icons += "o";
        rem -= 1;
        symbolCount++;
    }
    if (rem > 0) {
        icons += "+";
    }
    icons += "]\033[0m";
    return icons;
}

std::string Game::buildBoardLine(const Player& p, int row) const {
    std::string line = "  |";
    for (int c = 0; c < BOARD_COLS; c++) {
        line += p.renderCell(row, c);
    }
    line += "| ";

    if (row == 1) {
        line += " NEXT ";
    } else if (row == 2) {
        line += "+-----+";
    } else if (row == 3) {
        line += "| " + formatPuyoCell(p.getNext1Child(), false) + " |";
    } else if (row == 4) {
        line += "| " + formatPuyoCell(p.getNext1Axis(), false) + " |";
    } else if (row == 5) {
        line += "+-----+";
    } else if (row == 6) {
        line += " NEXT2";
    } else if (row == 7) {
        line += "+-----+";
    } else if (row == 8) {
        line += "| " + formatPuyoCell(p.getNext2Child(), false) + " |";
    } else if (row == 9) {
        line += "| " + formatPuyoCell(p.getNext2Axis(), false) + " |";
    } else if (row == 10) {
        line += "+-----+";
    } else if (row == 11) {
        if (p.getCurrentChain() > 0) {
            line += "\033[93m" + intToString(p.getCurrentChain()) + " CHAIN!\033[0m";
        } else if (p.isFallingGarbage()) {
            line += "\033[91mDANGER!\033[0m";
        }
    }

    return padRight(line, 34);
}

void Game::renderBattleFrame(int roundNumber, bool paused) const {
    const int PANEL_W = 34;
    const int LINE_W  = 74;
    std::string out = "";

    out += padRight("========================================================================", LINE_W) + "\n";

    std::string title = "  PUYO PUYO eSPORTS 雙人對戰  |  第 " + intToString(roundNumber) +
                        " 局（搶 " + intToString(targetWins) + " 勝制）";
    if (paused) {
        title += "  \033[93m[已暫停 PAUSED]\033[0m";
    }
    out += padRight(title, LINE_W) + "\n";
    out += padRight("========================================================================", LINE_W) + "\n";

    std::string p1Header = " [1P] " + player1.getName() +
                           "  勝:" + intToString(player1.getWins()) +
                           " (HP:" + intToString(player1.getHealth()) + ")";
    std::string p2Header = " [2P] " + player2.getName() +
                           "  勝:" + intToString(player2.getWins()) +
                           " (HP:" + intToString(player2.getHealth()) + ")";
    out += padRight(p1Header, PANEL_W) + " | " + padRight(p2Header, PANEL_W) + "\n";

    std::string p1Stat = " 分數: " + intToString(player1.getScore()) +
                         "   最高連鎖: " + intToString(player1.getMaxChain());
    std::string p2Stat = " 分數: " + intToString(player2.getScore()) +
                         "   最高連鎖: " + intToString(player2.getMaxChain());
    out += padRight(p1Stat, PANEL_W) + " | " + padRight(p2Stat, PANEL_W) + "\n";

    std::string p1Warn = " 預告干擾: " + formatNuisanceIcons(player1.getPendingNuisance());
    std::string p2Warn = " 預告干擾: " + formatNuisanceIcons(player2.getPendingNuisance());
    out += padRight(p1Warn, PANEL_W) + " | " + padRight(p2Warn, PANEL_W) + "\n";

    std::string borderLine = padRight("  +------------------+", PANEL_W);
    out += borderLine + " | " + borderLine + "\n";

    for (int r = 1; r < BOARD_ROWS; r++) {
        out += buildBoardLine(player1, r) + " | " + buildBoardLine(player2, r) + "\n";
    }

    out += borderLine + " | " + borderLine + "\n";

    std::string p1Msg = " \033[93m" + player1.getStatusText() + "\033[0m";
    std::string p2Msg = " \033[93m" + player2.getStatusText() + "\033[0m";
    out += padRight(p1Msg, PANEL_W) + " | " + padRight(p2Msg, PANEL_W) + "\n";

    out += padRight("------------------------------------------------------------------------", LINE_W) + "\n";
    out += padRight(" 1P(左): [A/D]左右移動 [W/E]順旋 [Q]逆旋 [S]加速落下   ({*}=旋轉軸心)", LINE_W) + "\n";
    out += padRight(" 2P(右): [←/→]左右移動 [↑/L]順旋 [K]逆旋 [↓]加速落下 | [P]暫停 [ESC]選單", LINE_W) + "\n";

    moveCursorHome();
    std::cout << out << std::flush;
}

bool Game::handleBattleInput(bool& paused) {
    bool p1SoftDropped = false;
    bool p2SoftDropped = false;

    while (true) {
        int key = platformPollKey();
        if (key == KEY_NONE) {
            break;
        }

        if (key == KEY_ESC) {
            return false;
        }

        if (key == 'p' || key == 'P') {
            paused = !paused;
            continue;
        }

        if (paused) {
            continue;
        }

        // 2P 方向鍵與旋轉操作（無直接下砸，僅 ↓ 加速落下）
        if (key == KEY_LEFT) {
            player2.moveLeft();
        } else if (key == KEY_RIGHT) {
            player2.moveRight();
        } else if (key == KEY_DOWN) {
            if (!p2SoftDropped) {
                player2.softDrop();
                p2SoftDropped = true;
            }
        } else if (key == KEY_UP || key == 'l' || key == 'L' || key == '.') {
            player2.rotateCW();
        } else if (key == 'k' || key == 'K' || key == ',') {
            player2.rotateCCW();
        }
        // 1P 左側按鍵操作（無直接下砸，僅 S 加速落下）
        else if (key == 'a' || key == 'A') {
            player1.moveLeft();
        } else if (key == 'd' || key == 'D') {
            player1.moveRight();
        } else if (key == 's' || key == 'S') {
            if (!p1SoftDropped) {
                player1.softDrop();
                p1SoftDropped = true;
            }
        } else if (key == 'w' || key == 'W' || key == 'e' || key == 'E') {
            player1.rotateCW();
        } else if (key == 'q' || key == 'Q') {
            player1.rotateCCW();
        }
    }

    // 支援長按加速落下（Windows 雙人硬體同步偵測；Linux 透過終端機連發進入上方 PollKey）
    if (!paused) {
        if (!p1SoftDropped && platformIsSoftDropHeld(1)) {
            player1.softDrop();
        }
        if (!p2SoftDropped && platformIsSoftDropHeld(2)) {
            player2.softDrop();
        }
    }

    return true;
}

void Game::startVersusMatch() {
    player1.resetForMatch(targetWins);
    player2.resetForMatch(targetWins);

    int roundNumber = 1;
    setCursorVisible(false);

    while (player1.getWins() < targetWins && player2.getWins() < targetWins) {
        unsigned int sharedSeed = static_cast<unsigned int>(std::time(NULL)) +
                                  static_cast<unsigned int>(roundNumber * 9973);
        player1.resetForRound(sharedSeed);
        player2.resetForRound(sharedSeed);

        clearScreen();
        bool paused = false;

        // 進入無緩衝即時按鍵模式（相容 Windows 與 Linux termios）
        platformEnterRawInput();
        platformFlushInput();

        // 單局即時對戰迴圈（每 45ms 更新一幀，讓氣泡與懲罰下砸動畫流暢清晰）
        while (!player1.isToppedOut() && !player2.isToppedOut()) {
            if (!handleBattleInput(paused)) {
                platformLeaveRawInput();
                setCursorVisible(true);
                clearScreen();
                return;
            }

            if (!paused) {
                bool p1Chaining = player1.isChaining();
                bool p2Chaining = player2.isChaining();

                player1.updateTick(*combatants[1], p2Chaining);
                player2.updateTick(*combatants[0], p1Chaining);
            }

            renderBattleFrame(roundNumber, paused);
            platformSleepMs(45);
        }

        platformLeaveRawInput();
        renderBattleFrame(roundNumber, false);

        std::cout << "\n========================================================================\n";
        if (player1.isToppedOut() && player2.isToppedOut()) {
            if (player1.getScore() >= player2.getScore()) {
                player1.addWin();
                player2.loseHealth(1);
                std::cout << "  第 " << roundNumber << " 局結束！雙方同時塞滿，由分數較高的 ["
                          << player1.getName() << "] 獲勝！\n";
            } else {
                player2.addWin();
                player1.loseHealth(1);
                std::cout << "  第 " << roundNumber << " 局結束！雙方同時塞滿，由分數較高的 ["
                          << player2.getName() << "] 獲勝！\n";
            }
        } else if (player2.isToppedOut()) {
            player1.addWin();
            player2.loseHealth(1);
            std::cout << "  第 " << roundNumber << " 局結束！恭喜 [1P " << player1.getName() << "] 拿下本局勝利！\n";
        } else {
            player2.addWin();
            player1.loseHealth(1);
            std::cout << "  第 " << roundNumber << " 局結束！恭喜 [2P " << player2.getName() << "] 拿下本局勝利！\n";
        }

        std::cout << "  目前比數： " << player1.getName() << " [" << player1.getWins() << " : "
                  << player2.getWins() << "] " << player2.getName() << "\n";
        std::cout << "========================================================================\n";

        if (player1.getWins() < targetWins && player2.getWins() < targetWins) {
            std::cout << "  請按 Enter 鍵進入下一局（或按 ESC 提前結束返回主選單）..." << std::flush;
            while (true) {
                int key = platformWaitKey();
                if (key == KEY_ENTER || key == ' ') {
                    break;
                }
                if (key == KEY_ESC) {
                    setCursorVisible(true);
                    clearScreen();
                    return;
                }
            }
        }
        roundNumber++;
    }

    bool p1WonMatch = (player1.getWins() > player2.getWins());

    if (loggedInP1 >= 0 && loggedInP1 < static_cast<int>(accounts.size())) {
        accounts[loggedInP1].recordMatch(p1WonMatch, player1.getMaxChain(), player1.getBestRoundScore());
    }
    if (loggedInP2 >= 0 && loggedInP2 < static_cast<int>(accounts.size())) {
        accounts[loggedInP2].recordMatch(!p1WonMatch, player2.getMaxChain(), player2.getBestRoundScore());
    }
    if (loggedInP1 >= 0 || loggedInP2 >= 0) {
        saveAccounts();
    }

    MatchRecord rec;
    rec.p1Name = player1.getName();
    rec.p2Name = player2.getName();
    rec.p1Wins = player1.getWins();
    rec.p2Wins = player2.getWins();
    rec.p1MaxChain = player1.getMaxChain();
    rec.p2MaxChain = player2.getMaxChain();
    rec.winnerName = p1WonMatch ? player1.getName() : player2.getName();

    records.push_back(rec);
    saveRecords();

    std::cout << "\n  *** 整場比賽結束！最終優勝者： " << rec.winnerName << " ！ ***\n";
    if (loggedInP1 >= 0 || loggedInP2 >= 0) {
        std::cout << "  已登入玩家的個人生涯戰績已同步更新至 " << accountFile << "！\n";
    }
    std::cout << "  對戰紀錄已儲存至 " << recordFile << "。請按 Enter 鍵返回主選單..." << std::flush;
    while (true) {
        int key = platformWaitKey();
        if (key == KEY_ENTER || key == KEY_ESC || key == ' ') {
            break;
        }
    }

    setCursorVisible(true);
    clearScreen();
}

// =========================================================
// 帳號註冊、雙人登入與登出子系統（供 FTXUI 選單呼叫）
// =========================================================
bool Game::registerAccount(const std::string& username, const std::string& password,
                           const std::string& confirm, int bindSlot, std::string& message) {
    try {
        if (username.empty()) {
            throw std::invalid_argument("帳號名稱不可為空！");
        }
        if (!isPlainToken(username)) {
            throw std::invalid_argument("帳號名稱只能使用英數符號，不可包含空白或中文！");
        }
        if (username.length() < 3 || username.length() > 12) {
            throw std::length_error("帳號名稱長度必須介於 3 到 12 個字元之間！");
        }
        if (findAccountIndex(username) != -1) {
            throw std::runtime_error("此帳號名稱「" + username + "」已經被註冊過了！");
        }
        if (password.length() < 4) {
            throw std::length_error("密碼長度至少需要 4 個字元！");
        }
        if (!isPlainToken(password)) {
            throw std::invalid_argument("密碼只能使用英數符號，不可包含空白或中文！");
        }
        if (password != confirm) {
            throw std::invalid_argument("兩次輸入的密碼不一致！");
        }

        accounts.push_back(Account(username, password));
        saveAccounts();
        int newIdx = static_cast<int>(accounts.size()) - 1;

        message = "帳號「" + username + "」註冊完成！";
        if (bindSlot == 1 || bindSlot == 2) {
            if (bindSlot == 1) {
                loggedInP1 = newIdx;
                player1.setName(username);
            } else {
                loggedInP2 = newIdx;
                player2.setName(username);
            }
            message += " 已登入至 " + intToString(bindSlot) + "P。";
        }
        return true;
    } catch (const std::exception& e) {
        message = std::string("註冊失敗：") + e.what();
        return false;
    }
}

bool Game::loginPlayer(int playerNumber, const std::string& username,
                       const std::string& password, std::string& message) {
    try {
        if (accounts.empty()) {
            throw std::runtime_error("目前尚無任何已註冊帳號，請先到「註冊新帳號」建立！");
        }
        if (username.empty()) {
            throw std::invalid_argument("請輸入帳號名稱！");
        }

        int idx = findAccountIndex(username);
        if (idx == -1) {
            throw std::invalid_argument("找不到帳號「" + username + "」，請確認名稱或先完成註冊！");
        }
        if (!accounts[idx].checkPassword(password)) {
            throw std::invalid_argument("密碼錯誤，登入失敗！");
        }
        if (playerNumber == 1 && loggedInP2 == idx) {
            throw std::runtime_error("此帳號目前已在 2P 登入中，雙人對戰請登入不同帳號！");
        }
        if (playerNumber == 2 && loggedInP1 == idx) {
            throw std::runtime_error("此帳號目前已在 1P 登入中，雙人對戰請登入不同帳號！");
        }

        if (playerNumber == 1) {
            loggedInP1 = idx;
            player1.setName(accounts[idx].getUsername());
        } else {
            loggedInP2 = idx;
            player2.setName(accounts[idx].getUsername());
        }

        message = "歡迎回來，" + accounts[idx].getUsername() + "！已登入至 " +
                  intToString(playerNumber) + "P。";
        return true;
    } catch (const std::exception& e) {
        message = std::string("登入失敗：") + e.what();
        return false;
    }
}

void Game::logoutPlayer(int playerNumber) {
    if (playerNumber == 1) {
        loggedInP1 = -1;
        player1.setName("Guest1");
    } else if (playerNumber == 2) {
        loggedInP2 = -1;
        player2.setName("Guest2");
    }
}

bool Game::isPlayerLoggedIn(int playerNumber) const {
    return getLoggedInAccount(playerNumber) != NULL;
}

std::string Game::getPlayerName(int playerNumber) const {
    return (playerNumber == 1) ? player1.getName() : player2.getName();
}

const Account* Game::getLoggedInAccount(int playerNumber) const {
    int idx = (playerNumber == 1) ? loggedInP1 : loggedInP2;
    if (idx >= 0 && idx < static_cast<int>(accounts.size())) {
        return &accounts[idx];
    }
    return NULL;
}

int Game::getTargetWins() const {
    return targetWins;
}

void Game::setTargetWins(int wins) {
    targetWins = clampValue(wins, 1, 5);
}

std::vector<Account> Game::getSortedAccounts() const {
    // 複製一份帳號清單並使用重載過的 Account::operator> 進行簡單排序
    std::vector<Account> sortedList = accounts;
    int n = static_cast<int>(sortedList.size());
    for (int i = 0; i < n - 1; i++) {
        for (int j = i + 1; j < n; j++) {
            if (sortedList[j] > sortedList[i]) {
                Account temp = sortedList[i];
                sortedList[i] = sortedList[j];
                sortedList[j] = temp;
            }
        }
    }
    return sortedList;
}

const std::vector<MatchRecord>& Game::getRecords() const {
    return records;
}

OnlineClient& Game::getOnlineClient() {
    return onlineClient;
}

// =========================================================
// 檔案讀寫 (File I/O) 與例外處理 (Exception Handling)
// =========================================================
void Game::loadAccounts() {
    accounts.clear();
    std::ifstream fin(accountFile.c_str());
    if (!fin.is_open()) {
        return;
    }

    try {
        std::string user, pass;
        int w, l, chain, score;
        while (fin >> user >> pass >> w >> l >> chain >> score) {
            if (w < 0 || l < 0 || chain < 0 || score < 0) {
                throw std::runtime_error("帳號資料檔包含異常的負數統計值");
            }
            accounts.push_back(Account(user, pass, w, l, chain, score));
        }
    } catch (const std::exception& e) {
        std::cerr << "[讀檔警告] 載入帳號資料異常: " << e.what() << "\n";
    }
    fin.close();
}

void Game::saveAccounts() const {
    try {
        std::ofstream fout(accountFile.c_str());
        if (!fout.is_open()) {
            throw std::runtime_error("無法寫入帳號檔案: " + accountFile);
        }

        for (int i = 0; i < static_cast<int>(accounts.size()); i++) {
            const Account& acc = accounts[i];
            fout << acc.getUsername() << " "
                 << acc.getPassword() << " "
                 << acc.getWins() << " "
                 << acc.getLosses() << " "
                 << acc.getBestChain() << " "
                 << acc.getHighScore() << "\n";
        }
        fout.close();
    } catch (const std::exception& e) {
        std::cerr << "[存檔錯誤] " << e.what() << "\n";
    }
}

void Game::loadRecords() {
    records.clear();
    std::ifstream fin(recordFile.c_str());
    if (!fin.is_open()) {
        return;
    }

    try {
        MatchRecord rec;
        while (fin >> rec.p1Name >> rec.p2Name >> rec.p1Wins >> rec.p2Wins
                   >> rec.p1MaxChain >> rec.p2MaxChain >> rec.winnerName) {
            if (rec.p1Wins < 0 || rec.p2Wins < 0) {
                throw std::runtime_error("戰績檔案包含不合理的負數勝場資料");
            }
            records.push_back(rec);
        }
    } catch (const std::exception& e) {
        std::cerr << "[讀檔警告] 讀取歷史戰績時發生異常: " << e.what() << "\n";
    }
    fin.close();
}

void Game::saveRecords() const {
    try {
        std::ofstream fout(recordFile.c_str());
        if (!fout.is_open()) {
            throw std::runtime_error("無法開啟戰績檔案進行寫入: " + recordFile);
        }

        for (int i = 0; i < static_cast<int>(records.size()); i++) {
            const MatchRecord& rec = records[i];
            fout << rec.p1Name << " "
                 << rec.p2Name << " "
                 << rec.p1Wins << " "
                 << rec.p2Wins << " "
                 << rec.p1MaxChain << " "
                 << rec.p2MaxChain << " "
                 << rec.winnerName << "\n";
        }
        fout.close();
    } catch (const std::exception& e) {
        std::cerr << "[存檔錯誤] " << e.what() << "\n";
    }
}

void Game::run() {
    // 選單狀態（輸入框內容、目前分頁）保存在 menu 物件中，
    // 每次對戰結束返回選單時都會維持玩家上次的位置
    MenuUI menu(*this);

    while (true) {
        MenuRequest req = menu.show();

        if (req.action == MenuRequest::QUIT) {
            break;
        }

        clearScreen();
        if (req.action == MenuRequest::LOCAL_MATCH) {
            startVersusMatch();
        } else if (req.action == MenuRequest::HOST_ROOM) {
            onlineClient.hostRoom(req.targetWins);
        } else if (req.action == MenuRequest::JOIN_ROOM) {
            onlineClient.joinRoom(req.roomId);
        } else if (req.action == MenuRequest::DIRECT_HOST) {
            onlineClient.directHost(req.nickname, req.directPort, req.targetWins);
        } else if (req.action == MenuRequest::DIRECT_JOIN) {
            onlineClient.directJoin(req.nickname, req.directIp, req.directPort);
        }
        clearScreen();
    }

    clearScreen();
    std::cout << "感謝遊玩《C++ 魔法氣泡雙人對戰》，再見！\n";
}
