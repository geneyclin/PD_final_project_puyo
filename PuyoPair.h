#ifndef PUYOPAIR_H
#define PUYOPAIR_H

#include "Position.h"
#include "Board.h"

// 雙色相連氣泡類別（包含一顆「軸心氣泡」與一顆「子氣泡」）
class PuyoPair {
private:
    Position axisPos; // 軸心氣泡座標
    int axisColor;    // 軸心氣泡顏色
    int childColor;   // 子氣泡顏色
    int dir;          // 子氣泡相對方向：0=上, 1=右, 2=下, 3=左

    // 檢查指定的軸心座標與方向是否可合法放置於盤面上
    bool canPlace(Position testAxis, int testDir, const Board& board) const;

    // 旋轉共用邏輯（delta = 1 為順時針，delta = 3 為逆時針）
    void rotate(int delta, const Board& board);

public:
    PuyoPair();
    PuyoPair(int aColor, int cColor);

    // 重設生成位置與顏色
    void spawn(int aColor, int cColor);

    Position getAxisPos() const;
    Position getChildPos() const;
    int getAxisColor() const;
    int getChildColor() const;

    // 移動與旋轉操作
    bool moveLeft(const Board& board);
    bool moveRight(const Board& board);
    bool moveDown(const Board& board);
    void rotateClockwise(const Board& board);
    void rotateCounterClockwise(const Board& board);

    // 將目前這組氣泡固定寫入盤面
    void lockToBoard(Board& board) const;
};

#endif
