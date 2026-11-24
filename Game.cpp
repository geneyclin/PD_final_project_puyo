#include "Game.h"
#include "Platform.h"
#include "Utils.h"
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

std::string Game::readMaskedPassword() const {
    std::string pass = "";
    while (true) {
        int ch = platformWaitKey();
        if (ch == KEY_ENTER) {
            std::cout << "\n";
            break;
        } else if (ch == KEY_BACKSPACE) {
            if (!pass.empty()) {
                pass.erase(pass.length() - 1);
                std::cout << "\b \b" << std::flush;
            }
        } else if (ch >= 33 && ch <= 126) {
            pass += static_cast<char>(ch);
            std::cout << "*" << std::flush;
        }
    }
    return pass;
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
    out += padRight(" 1P(左): [A/D]左右移動 [W/E]順旋 [Q]逆旋 [S]加速落下   ({R}=旋轉軸心)", LINE_W) + "\n";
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
// 帳號註冊、雙人登入與登出子系統
// =========================================================
void Game::accountMenu() {
    clearScreen();
    while (true) {
        std::cout << "====================================================\n";
        std::cout << "               玩家帳號註冊與雙人登入\n";
        std::cout << "====================================================\n";
        std::cout << "  [1P 目前身分]： ";
        if (loggedInP1 >= 0) {
            std::cout << "\033[92m" << accounts[loggedInP1].getUsername() << "\033[0m ("
                      << accounts[loggedInP1].getWins() << "勝 "
                      << accounts[loggedInP1].getLosses() << "敗 / 最高連鎖 "
                      << accounts[loggedInP1].getBestChain() << ")\n";
        } else {
            std::cout << "未登入（訪客 " << player1.getName() << "）\n";
        }

        std::cout << "  [2P 目前身分]： ";
        if (loggedInP2 >= 0) {
            std::cout << "\033[96m" << accounts[loggedInP2].getUsername() << "\033[0m ("
                      << accounts[loggedInP2].getWins() << "勝 "
                      << accounts[loggedInP2].getLosses() << "敗 / 最高連鎖 "
                      << accounts[loggedInP2].getBestChain() << ")\n";
        } else {
            std::cout << "未登入（訪客 " << player2.getName() << "）\n";
        }

        std::cout << "----------------------------------------------------\n";
        std::cout << "  1. 註冊新帳號 (Register)\n";
        std::cout << "  2. 1P 玩家登入 (Login 1P)\n";
        std::cout << "  3. 2P 玩家登入 (Login 2P)\n";
        std::cout << "  4. 登出帳號 (Logout)\n";
        std::cout << "  0. 返回主選單\n";
        std::cout << "====================================================\n";
        std::cout << "請輸入選項編號 (0-4): ";

        std::string subChoice;
        if (!std::getline(std::cin, subChoice)) {
            break;
        }

        if (subChoice == "1") {
            registerAccount();
        } else if (subChoice == "2") {
            loginPlayer(1);
        } else if (subChoice == "3") {
            loginPlayer(2);
        } else if (subChoice == "4") {
            logoutMenu();
        } else if (subChoice == "0") {
            clearScreen();
            break;
        } else {
            clearScreen();
            std::cout << "\033[91m[提示] 無效的選項，請輸入 0 ~ 4！\033[0m\n\n";
        }
    }
}

void Game::registerAccount() {
    clearScreen();
    std::cout << "====================================================\n";
    std::cout << "                    註冊新玩家帳號\n";
    std::cout << "====================================================\n";

    try {
        std::string username;
        std::cout << "請輸入新帳號名稱（3~12 個英數字元，不可含空白）: ";
        std::getline(std::cin, username);

        if (username.empty()) {
            throw std::invalid_argument("帳號名稱不可為空！");
        }
        if (username.find(' ') != std::string::npos || username.find('\t') != std::string::npos) {
            throw std::invalid_argument("帳號名稱不可包含空白字元！");
        }
        if (username.length() < 3 || username.length() > 12) {
            throw std::length_error("帳號名稱長度必須介於 3 到 12 個字元之間！");
        }
        if (findAccountIndex(username) != -1) {
            throw std::runtime_error("此帳號名稱「" + username + "」已經被註冊過了！");
        }

        std::cout << "請設定密碼（至少 4 個英數符號，輸入時以 * 顯示）: ";
        std::string pass1 = readMaskedPassword();
        if (pass1.length() < 4) {
            throw std::length_error("密碼長度至少需要 4 個字元！");
        }

        std::cout << "請再次輸入密碼確認: ";
        std::string pass2 = readMaskedPassword();
        if (pass1 != pass2) {
            throw std::invalid_argument("兩次輸入的密碼不一致，註冊取消！");
        }

        Account newAcc(username, pass1);
        accounts.push_back(newAcc);
        saveAccounts();
        int newIdx = static_cast<int>(accounts.size()) - 1;

        std::cout << "\n\033[92m[成功] 帳號「" << username << "」註冊完成！\033[0m\n";
        std::cout << "是否直接將此帳號設為目前對戰玩家？(輸入 1=登入1P, 2=登入2P, 直接按 Enter=暫不登入): ";
        std::string bindSlot;
        std::getline(std::cin, bindSlot);

        if (bindSlot == "1") {
            loggedInP1 = newIdx;
            player1.setName(username);
            std::cout << "已將「" << username << "」登入至 1P！\n";
        } else if (bindSlot == "2") {
            loggedInP2 = newIdx;
            player2.setName(username);
            std::cout << "已將「" << username << "」登入至 2P！\n";
        }
    } catch (const std::exception& e) {
        std::cout << "\n\033[91m[註冊失敗] " << e.what() << "\033[0m\n";
    }

    std::cout << "\n請按任意鍵返回帳號選單...";
    platformWaitKey();
    clearScreen();
}

void Game::loginPlayer(int playerNumber) {
    clearScreen();
    std::cout << "====================================================\n";
    std::cout << "                    " << playerNumber << "P 玩家帳號登入\n";
    std::cout << "====================================================\n";

    try {
        if (accounts.empty()) {
            throw std::runtime_error("系統目前尚無任何已註冊帳號，請先選擇「註冊新帳號」！");
        }

        std::string username;
        std::cout << "請輸入帳號名稱: ";
        std::getline(std::cin, username);

        int idx = findAccountIndex(username);
        if (idx == -1) {
            throw std::invalid_argument("找不到帳號「" + username + "」，請確認名稱或先完成註冊！");
        }

        std::cout << "請輸入密碼: ";
        std::string pass = readMaskedPassword();

        if (!accounts[idx].checkPassword(pass)) {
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

        std::cout << "\n\033[92m[登入成功] 歡迎回來，" << accounts[idx].getUsername()
                  << "！已綁定至 " << playerNumber << "P。\033[0m\n";
    } catch (const std::exception& e) {
        std::cout << "\n\033[91m[登入失敗] " << e.what() << "\033[0m\n";
    }

    std::cout << "\n請按任意鍵返回帳號選單...";
    platformWaitKey();
    clearScreen();
}

void Game::logoutMenu() {
    clearScreen();
    std::cout << "====================================================\n";
    std::cout << "                      登出玩家帳號\n";
    std::cout << "====================================================\n";
    std::cout << "  1. 登出 1P（目前：" << player1.getName() << "）\n";
    std::cout << "  2. 登出 2P（目前：" << player2.getName() << "）\n";
    std::cout << "  3. 雙方同時登出\n";
    std::cout << "  0. 取消返回\n";
    std::cout << "請選擇: ";

    std::string sel;
    std::getline(std::cin, sel);

    if (sel == "1") {
        loggedInP1 = -1;
        player1.setName("Guest1");
        std::cout << "\n1P 已登出並恢復為訪客 Guest1。\n";
    } else if (sel == "2") {
        loggedInP2 = -1;
        player2.setName("Guest2");
        std::cout << "\n2P 已登出並恢復為訪客 Guest2。\n";
    } else if (sel == "3") {
        loggedInP1 = -1;
        loggedInP2 = -1;
        player1.setName("Guest1");
        player2.setName("Guest2");
        std::cout << "\n1P 與 2P 皆已登出。\n";
    } else {
        clearScreen();
        return;
    }

    std::cout << "請按任意鍵返回帳號選單...";
    platformWaitKey();
    clearScreen();
}

void Game::configureMatchSettings() {
    clearScreen();
    std::cout << "====================================================\n";
    std::cout << "                    對戰賽制設定\n";
    std::cout << "====================================================\n";
    std::cout << "目前搶勝局數: 搶 " << targetWins << " 勝\n\n";

    try {
        std::cout << "請輸入搶勝局數 (1 ~ 5，例如輸入 2 代表三戰兩勝 BO3，直接按 Enter 維持原設定): ";
        std::string winsInput;
        std::getline(std::cin, winsInput);

        if (!winsInput.empty()) {
            std::istringstream iss(winsInput);
            int parsedWins = 0;
            char extraChar = 0;
            if (!(iss >> parsedWins) || (iss >> extraChar)) {
                throw std::invalid_argument("搶勝局數必須為純整數！");
            }
            if (parsedWins < 1 || parsedWins > 5) {
                throw std::out_of_range("搶勝局數必須介於 1 到 5 之間！");
            }
            targetWins = parsedWins;
            std::cout << "\n\033[92m賽制已更新為「搶 " << targetWins << " 勝制」！\033[0m\n";
        } else {
            std::cout << "\n維持原賽制設定。\n";
        }
    } catch (const std::exception& e) {
        std::cout << "\n\033[91m[輸入錯誤] " << e.what() << "\033[0m\n";
    }

    std::cout << "請按任意鍵返回主選單...";
    platformWaitKey();
    clearScreen();
}

void Game::showInstructions() const {
    clearScreen();
    std::cout << "====================================================================\n";
    std::cout << "             《魔法氣泡 Puyo Puyo eSports》規則與操作說明\n";
    std::cout << "====================================================================\n";
    std::cout << "【重要提醒】開始對戰前，請將電腦輸入法切換為「英文 (ENG)」模式！\n\n";
    std::cout << "【遊戲規則】\n";
    std::cout << " 1. 每次從上方落下一組 2 顆相連氣泡，大括號 {R} 代表旋轉軸心氣泡。\n";
    std::cout << " 2. 依照正統 Puyo Puyo 規則，氣泡「只能加速落下，不能瞬間下砸到底」。\n";
    std::cout << " 3. 上下左右相連達 4 顆（含）以上同色氣泡即可消除；上方氣泡逐格落下後\n";
    std::cout << "    若再次湊滿 4 顆同色氣泡，將觸發高倍率的「連鎖 (Chain)」！\n";
    std::cout << " 4. 消除產生的攻擊分數會換算成「懲罰干擾氣泡 [@]」進入對手預告區；\n";
    std::cout << "    當對手放置氣泡且未觸發消除時，干擾氣泡會從頂端一排排砸落下來！\n";
    std::cout << " 5. 相殺（抵銷）：在預告干擾砸落前，若自己成功消除氣泡，可優先抵銷\n";
    std::cout << "    預告區的干擾氣泡，多出的威力還會反擊回對手！\n";
    std::cout << " 6. 頂端左起第 3 欄的紅色「X」位置若被氣泡堵住，該局即判定敗北。\n\n";
    std::cout << "【雙人同機按鍵配置】\n";
    std::cout << "  1P（左側鍵盤）                2P（右側鍵盤）\n";
    std::cout << "  - 左右移動： A / D            - 左右移動： ← / →（方向鍵）\n";
    std::cout << "  - 順時針旋： W 或 E           - 順時針旋： ↑ 或 L 或 .\n";
    std::cout << "  - 逆時針旋： Q                - 逆時針旋： K 或 ,\n";
    std::cout << "  - 加速落下： S（可按住加速）  - 加速落下： ↓（可按住加速）\n";
    std::cout << "  - 系統控制： P 暫停 / 繼續    | ESC 結束對戰返回選單\n";
    std::cout << "====================================================================\n";
    std::cout << "請按任意鍵返回主選單...";
    platformWaitKey();
    clearScreen();
}

void Game::showLeaderboardAndRecords() const {
    clearScreen();
    std::cout << "========================================================================\n";
    std::cout << "                         註冊玩家生涯排行榜\n";
    std::cout << "========================================================================\n";

    if (accounts.empty()) {
        std::cout << "  目前尚無已註冊的玩家帳號。\n";
    } else {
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

        for (int i = 0; i < n; i++) {
            std::cout << "  #" << (i + 1) << "  " << sortedList[i] << "\n";
        }
    }

    std::cout << "\n========================================================================\n";
    std::cout << "                          近期雙人對戰紀錄\n";
    std::cout << "========================================================================\n";

    if (records.empty()) {
        std::cout << "  目前尚無對戰紀錄，快開始第一場雙人對戰吧！\n";
    } else {
        int total = static_cast<int>(records.size());
        int startIdx = (total > 10) ? (total - 10) : 0;
        for (int i = startIdx; i < total; i++) {
            std::cout << "  " << (i + 1) << ". " << records[i] << "\n";
        }
    }

    std::cout << "========================================================================\n";
    std::cout << "請按任意鍵返回主選單...";
    platformWaitKey();
    clearScreen();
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
    clearScreen();

    while (true) {
        std::cout << "========================================================\n";
        std::cout << "       C++ 魔法氣泡雙人對戰 (Puyo Puyo eSports)\n";
        std::cout << "========================================================\n";
        std::cout << "  [1P 玩家]： " << player1.getName()
                  << (loggedInP1 >= 0 ? " \033[92m(已登入)\033[0m" : " \033[90m(訪客)\033[0m") << "\n";
        std::cout << "  [2P 玩家]： " << player2.getName()
                  << (loggedInP2 >= 0 ? " \033[92m(已登入)\033[0m" : " \033[90m(訪客)\033[0m") << "\n";
        std::cout << "  [目前賽制]： 搶 " << targetWins << " 勝制\n";
        std::cout << "  [貼心提示]： 對戰前請先切換至「英文輸入法 (ENG)」\n";
        std::cout << "--------------------------------------------------------\n";
        std::cout << "  1. 開始單機雙人對戰 (1P vs 2P 同機互打)\n";
        std::cout << "  2. 線上世界大廳與 P2P 對戰 (UDP Hole Punching)\n";
        std::cout << "  3. 本機帳號註冊與雙人登入系統\n";
        std::cout << "  4. 查看本機玩家排行榜與歷史戰績\n";
        std::cout << "  5. 設定單機搶勝局數 (BO1 ~ BO9)\n";
        std::cout << "  6. 規則與雙人按鍵說明\n";
        std::cout << "  0. 離開遊戲\n";
        std::cout << "========================================================\n";
        std::cout << "請輸入選項編號 (0-6): ";

        std::string choice;
        if (!std::getline(std::cin, choice)) {
            break;
        }

        if (choice == "1") {
            startVersusMatch();
        } else if (choice == "2") {
            onlineClient.runLobbyMenu();
        } else if (choice == "3") {
            accountMenu();
        } else if (choice == "4") {
            showLeaderboardAndRecords();
        } else if (choice == "5") {
            configureMatchSettings();
        } else if (choice == "6") {
            showInstructions();
        } else if (choice == "0") {
            std::cout << "\n感謝遊玩《C++ 魔法氣泡雙人對戰》，再見！\n";
            break;
        } else {
            clearScreen();
            std::cout << "\033[91m[提示] 無效的選項，請輸入 0 ~ 6！\033[0m\n\n";
        }
    }
}
