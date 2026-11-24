#ifndef BOARD_H
#define BOARD_H

#include <vector>
#include "Position.h"

const int BOARD_ROWS = 13; // 第 0 列為頂端隱藏緩衝列，第 1~12 列為可視盤面
const int BOARD_COLS = 6;  // 盤面寬度 6 格
const int DEATH_ROW  = 1;  // 敗北判定列（可視最上列）
const int DEATH_COL  = 2;  // 敗北判定欄（左起第 3 欄，即 X 記號位置）

class Board {
private:
    int grid[BOARD_ROWS][BOARD_COLS];

    // 使用遞迴 (DFS) 找出上下左右相連的同色氣泡群組
    void collectConnected(Position pos, int targetColor,
                          bool visited[BOARD_ROWS][BOARD_COLS],
                          std::vector<Position>& group) const;

public:
    Board();

    // 清空整個盤面
    void clear();

    // 判斷座標是否在盤面範圍內
    bool isInside(const Position& pos) const;

    // 判斷該座標是否在範圍內且為空格
    bool isEmpty(const Position& pos) const;

    // 讀取與設定格子內容（包含範圍檢查與例外處理）
    int getCell(int r, int c) const;
    void setCell(int r, int c, int color);

    // 單步重力動畫：讓所有懸空的氣泡往下掉「一格」；若有氣泡移動則回傳 true
    bool stepGravityOneRow();

    // 一次將所有懸空氣泡直接落到底
    bool applyGravity();

    // 檢查並消除 4 個以上相連的同色氣泡（含相鄰干擾氣泡），回傳消除顆數並計算得分
    int clearMatches(int chainNumber, int& stepScore, bool& isAllClear);

    // 在頂端緩衝列（第 0 列）生成一排（最多 6 顆）干擾氣泡，配合單步重力形成下砸動畫
    void spawnGarbageRow(int count, unsigned int& rngState);

    // 判斷死亡點 (DEATH_ROW, DEATH_COL) 是否被塞滿
    bool isToppedOut() const;
};

#endif
