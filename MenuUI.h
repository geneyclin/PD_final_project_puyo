#ifndef MENUUI_H
#define MENUUI_H

#include <string>
#include <vector>
#include "OnlineClient.h"

class Game;

// =========================================================
// 選單回傳給 Game::run() 的要求：
// FTXUI 選單本身只負責設定與帳號操作，真正進入對戰時會先關閉選單，
// 再交由原本的 ASCII 對戰畫面執行，結束後重新開啟選單
// =========================================================
struct MenuRequest {
    enum Action { QUIT, LOCAL_MATCH, HOST_ROOM, JOIN_ROOM, DIRECT_HOST, DIRECT_JOIN };

    Action action;
    int targetWins;       // 開房或直連房主的搶勝局數
    int roomId;           // JOIN_ROOM 使用：要加入的房號
    std::string nickname; // 免 Server IP 直連使用的玩家暱稱
    std::string directIp; // DIRECT_JOIN 使用：房主 IP
    int directPort;       // 免 Server IP 直連使用的 UDP Port

    MenuRequest()
        : action(QUIT),
          targetWins(2),
          roomId(0),
          nickname("Player1"),
          directIp("127.0.0.1"),
          directPort(6000) {}
};

// 選單上顯示的操作結果訊息
struct UiMessage {
    enum Level { INFO, SUCCESS, ERR };

    std::string text;
    Level level;

    UiMessage() : text(""), level(INFO) {}
    UiMessage(const std::string& t, Level l) : text(t), level(l) {}
};

// =========================================================
// FTXUI 圖形化終端機選單 (MenuUI)
// 分頁：本機對戰 / 本機帳號 / 線上對戰 / IP 直連 / 排行榜 / 遊戲說明 / 離開
// 所有輸入框內容與目前分頁都保存在成員變數中，對戰結束回到選單時會維持原狀
// =========================================================
class MenuUI {
private:
    Game& game;
    OnlineClient& online;

    int navSelected;

    // ---- 本機對戰 ----
    int localWinsIndex;          // 0~4 對應搶 1~5 勝

    // ---- 本機帳號 ----
    int accountMode;             // 0 = 登入, 1 = 註冊
    int loginSlot;               // 0 = 1P, 1 = 2P
    std::string loginUser;
    std::string loginPass;
    std::string regUser;
    std::string regPass;
    std::string regConfirm;
    int regBind;                 // 0 = 不登入, 1 = 登入 1P, 2 = 登入 2P
    UiMessage accountMsg;

    // ---- 線上對戰（三步驟：伺服器 → 帳號 → 大廳）----
    int onlineStep;
    bool serverVerified;
    std::string serverIpInput;
    std::string serverPortInput;
    int worldMode;               // 0 = 登入, 1 = 註冊
    int worldAuthView;           // 0 = 尚未登入表單, 1 = 已登入資訊
    std::string worldUser;
    std::string worldPass;
    std::string worldConfirm;
    std::vector<RoomInfo> rooms;
    std::vector<std::string> roomEntries;
    int roomSelected;
    int hostWinsIndex;
    UiMessage onlineMsg;

    // ---- 免 Server IP 直連 ----
    int directMode;              // 0 = 當房主等待連入, 1 = 輸入對方 IP 加入
    std::string directNickInput;
    std::string directIpInput;
    std::string directPortInput;
    int directWinsIndex;
    std::string cachedLocalIp;
    UiMessage directMsg;

    // ---- 排行榜 ----
    int rankMode;                // 0 = 本機排行, 1 = 本機戰績, 2 = 世界排行
    bool worldRankLoaded;
    std::vector<std::string> worldRanks;
    std::vector<std::string> worldMatches;
    UiMessage rankMsg;

    void refreshRooms();
    void refreshWorldRank();

public:
    explicit MenuUI(Game& g);

    // 開啟全螢幕選單，直到玩家選擇開始對戰或離開遊戲才回傳
    MenuRequest show();
};

#endif
