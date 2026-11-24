#ifndef PLAYER_H
#define PLAYER_H

#include <string>
#include "Character.h"
#include "Board.h"
#include "PuyoPair.h"

// 玩家盤面運行狀態常數
const int PLAYER_STATE_FALLING      = 0; // 控制氣泡下落中
const int PLAYER_STATE_GRAVITY      = 1; // 懸空氣泡逐格掉落動畫中
const int PLAYER_STATE_CHECK_MATCH  = 2; // 檢查連線消除與連鎖中
const int PLAYER_STATE_GARBAGE_FALL = 3; // 懲罰干擾氣泡由上往下砸落動畫中
const int PLAYER_STATE_TOPPED_OUT   = 4; // 死亡點被填滿，本局落敗

// =========================================================
// 玩家類別 (Player) - 繼承自 Character
// 管理單一玩家的盤面、落下中氣泡、NEXT 預告、連鎖計算、相殺與懲罰落下動畫
// =========================================================
class Player : public Character {
private:
    Board board;
    PuyoPair currentPair;

    // 預告氣泡（NEXT 與 NEXT2）
    int next1Axis;
    int next1Child;
    int next2Axis;
    int next2Child;

    // 隨機數種子（雙人共用相同 colorSeed 確保雙方拿到完全相同的氣泡序列）
    unsigned int colorSeed;
    unsigned int garbageSeed;

    // 對戰數據
    int wins;             // 本場比賽累計勝局數
    int score;            // 本局得分
    int bestRoundScore;   // 本場比賽單局最高得分（供帳號紀錄統計）
    int currentChain;     // 目前連鎖數
    int maxChain;         // 本場對戰最高連鎖紀錄
    int leftoverPoints;   // 換算干擾氣泡後未滿 70 分的餘數累積
    int outgoingAttack;   // 本次連鎖步驟準備送出的干擾氣泡數
    int garbageToSpawn;   // 尚待從頂端分批降下的懲罰干擾氣泡數
    bool allClearBonus;   // 是否持有「全消 (All Clear)」下次連鎖獎勵

    // 狀態機計時控制
    int state;
    int tickCounter;
    int dropInterval;     // 自然下落間隔（單位：tick）
    int stateTimer;       // 消除展示與著地停頓計時

    // 畫面提示文字（例如 "2 CHAIN!", "相殺抵銷!", "警告! 懲罰氣泡下砸!"）
    std::string statusText;
    int statusTimer;

    // 線上 P2P 對戰時，用於鏡像顯示遠端對手盤面狀態
    bool remoteMirrorMode;
    char remoteGrid[BOARD_ROWS][BOARD_COLS];

    // 產生下一顆隨機顏色 (1~4)
    int nextRandomColor();

    // 將 NEXT 佇列推進並生成新的一組落下氣泡
    void spawnNextPair();

    // 將目前控制的氣泡鎖定至盤面，進入逐格重力掉落與消除判定階段
    void lockCurrentPair();

public:
    Player(const std::string& n, int initialHp);

    // 重置整場比賽數據（勝場、最高連鎖、單局最高分、生命值）
    void resetForMatch(int matchLives);

    // 重置單局盤面（傳入雙方共用的隨機種子）
    void resetForRound(unsigned int sharedSeed);

    // 覆寫父類別純虛擬函式：先抵銷自身預告干擾，再將剩餘干擾送給對手
    virtual void attack(Character& target);

    // 玩家按鍵操作（僅在 PLAYER_STATE_FALLING 狀態下有效；Puyo Puyo 僅能加速不可直接下砸）
    void moveLeft();
    void moveRight();
    void rotateCW();
    void rotateCCW();
    void softDrop();

    // 每一個遊戲時間單位更新一次玩家狀態與動畫
    void updateTick(Character& opponent, bool opponentIsChaining);

    // 狀態查詢介面
    bool isChaining() const;
    bool isFallingGarbage() const;
    bool isToppedOut() const;
    int getWins() const;
    void addWin();
    int getScore() const;
    int getBestRoundScore() const;
    int getCurrentChain() const;
    int getMaxChain() const;
    std::string getStatusText() const;

    int getNext1Axis() const;
    int getNext1Child() const;
    int getNext2Axis() const;
    int getNext2Child() const;

    // 取得盤面指定格子的顯示字串（包含正在落下的雙色氣泡與下砸中的干擾氣泡）
    std::string renderCell(int r, int c) const;

    // 線上 P2P 同步介面：將本機盤面打包為單行字串，或套用遠端對手傳來的盤面快照
    void setRemoteMirrorMode(bool enabled);
    void setCustomStatus(const std::string& msg, int ticks);
    std::string serializeSnapshot() const;
    void applyRemoteSnapshot(const std::string& snapshotLine);
};

#endif
