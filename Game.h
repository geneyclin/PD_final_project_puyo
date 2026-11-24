#ifndef GAME_H
#define GAME_H

#include <iostream>
#include <string>
#include <vector>
#include "Character.h"
#include "Player.h"
#include "Account.h"
#include "OnlineClient.h"

// =========================================================
// 對戰歷史紀錄結構與輸出運算子重載 (Operator Overloading)
// =========================================================
struct MatchRecord {
    std::string p1Name;
    std::string p2Name;
    int p1Wins;
    int p2Wins;
    int p1MaxChain;
    int p2MaxChain;
    std::string winnerName;
};

// 重載 << 運算子，方便將單場對戰紀錄格式化輸出至終端機
std::ostream& operator<<(std::ostream& os, const MatchRecord& rec);

// =========================================================
// 遊戲主控類別 (Game) - 課程指定主類別
// 管理主選單、註冊登入系統、雙人即時對戰迴圈、畫面渲染與戰績存讀檔
// =========================================================
class Game {
private:
    Player player1;
    Player player2;
    Character* combatants[2]; // 透過基底類別指標管理對戰雙方（多型應用）

    int targetWins;           // 搶勝局數（預設 2 勝制 = BO3）

    // 帳號註冊與登入資料
    std::string accountFile;
    std::vector<Account> accounts;
    int loggedInP1;           // 1P 登入的帳號索引（-1 代表未登入訪客）
    int loggedInP2;           // 2P 登入的帳號索引（-1 代表未登入訪客）

    // 對戰歷史紀錄資料
    std::string recordFile;
    std::vector<MatchRecord> records;

    // 線上世界大廳與 UDP Hole Punching P2P 對戰模組
    OnlineClient onlineClient;

    // 終端機游標與畫面控制輔助
    void clearScreen() const;
    void moveCursorHome() const;
    void setCursorVisible(bool visible) const;

    // 密碼星號遮罩輸入輔助函式
    std::string readMaskedPassword() const;

    // 尋找帳號索引（找不到則回傳 -1）
    int findAccountIndex(const std::string& username) const;

    // 將干擾氣泡數轉為 Puyo Puyo 經典預告符號（#=30, O=6, o=1）
    std::string formatNuisanceIcons(int count) const;

    // 建立單一玩家某一列的畫面字串（固定寬度以便左右並排）
    std::string buildBoardLine(const Player& p, int row) const;

    // 繪製雙人並排即時對戰畫面
    void renderBattleFrame(int roundNumber, bool paused) const;

    // 處理對戰中的雙人鍵盤即時輸入（僅支援加速落下，無直接下砸）
    bool handleBattleInput(bool& paused);

    // 進行一場完整的搶勝制雙人對戰
    void startVersusMatch();

    // 選單子功能
    void accountMenu();
    void registerAccount();
    void loginPlayer(int playerNumber);
    void logoutMenu();
    void configureMatchSettings();
    void showInstructions() const;
    void showLeaderboardAndRecords() const;

    // 檔案讀寫 (File I/O) 與例外處理 (Exception Handling)
    void loadAccounts();
    void saveAccounts() const;
    void loadRecords();
    void saveRecords() const;

public:
    Game();

    // 啟動遊戲主選單迴圈
    void run();
};

#endif
