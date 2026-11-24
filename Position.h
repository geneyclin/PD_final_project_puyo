#ifndef POSITION_H
#define POSITION_H

#include <string>

// 氣泡顏色常數定義
const int PUYO_EMPTY   = 0; // 空格
const int PUYO_RED     = 1; // 紅氣泡
const int PUYO_GREEN   = 2; // 綠氣泡
const int PUYO_BLUE    = 3; // 藍氣泡
const int PUYO_YELLOW  = 4; // 黃氣泡
const int PUYO_GARBAGE = 5; // 干擾氣泡（透明／白色障礙氣泡）

// ==========================================
// 座標結構與運算子重載 (Operator Overloading)
// ==========================================
struct Position {
    int row;
    int col;

    Position() : row(0), col(0) {}
    Position(int r, int c) : row(r), col(c) {}

    // 重載 + 運算子：用於座標位移（移動、旋轉與四方向搜尋）
    Position operator+(const Position& other) const {
        return Position(row + other.row, col + other.col);
    }

    // 重載 == 運算子：判斷兩個座標是否相同
    bool operator==(const Position& other) const {
        return (row == other.row) && (col == other.col);
    }
};

// 取得氣泡在終端機上對應的彩色字元表示（固定 3 格半形寬度，確保對齊）
inline std::string formatPuyoCell(int color, bool isDeathMark) {
    if (color == PUYO_EMPTY) {
        if (isDeathMark) {
            return "\033[91m X \033[0m"; // 頂端死亡點記號
        }
        return " . ";
    }
    if (color == PUYO_RED) {
        return "\033[91m(R)\033[0m"; // 亮紅色
    }
    if (color == PUYO_GREEN) {
        return "\033[92m(G)\033[0m"; // 亮綠色
    }
    if (color == PUYO_BLUE) {
        return "\033[96m(B)\033[0m"; // 亮青藍色（在深色終端機比深藍更清晰）
    }
    if (color == PUYO_YELLOW) {
        return "\033[93m(Y)\033[0m"; // 亮黃色
    }
    if (color == PUYO_GARBAGE) {
        return "\033[90m[@]\033[0m"; // 灰色干擾氣泡
    }
    return " ? ";
}

#endif
