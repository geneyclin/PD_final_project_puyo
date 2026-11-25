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

// 取得氣泡在終端機上對應的彩色符號（固定 3 格半形寬度，去除英文字母避免眼花）
inline std::string formatPuyoCell(int color, bool isDeathMark) {
    if (color == PUYO_EMPTY) {
        if (isDeathMark) {
            return "\033[91m X \033[0m"; // 頂端死亡點記號
        }
        return " . ";
    }
    if (color == PUYO_RED) {
        return "\033[91m(*)\033[0m"; // 亮紅色
    }
    if (color == PUYO_GREEN) {
        return "\033[92m(*)\033[0m"; // 亮綠色
    }
    if (color == PUYO_BLUE) {
        return "\033[96m(*)\033[0m"; // 亮青藍色
    }
    if (color == PUYO_YELLOW) {
        return "\033[93m(*)\033[0m"; // 亮黃色
    }
    if (color == PUYO_GARBAGE) {
        return "\033[90m[@]\033[0m"; // 灰色干擾氣泡
    }
    return " ? ";
}

// 取得落下中「旋轉軸心氣泡」的表示（大括號 {*} 代表旋轉中心）
inline std::string formatAxisPuyoCell(int color) {
    if (color == PUYO_RED)    return "\033[91m{*}\033[0m";
    if (color == PUYO_GREEN)  return "\033[92m{*}\033[0m";
    if (color == PUYO_BLUE)   return "\033[96m{*}\033[0m";
    if (color == PUYO_YELLOW) return "\033[93m{*}\033[0m";
    return formatPuyoCell(color, false);
}

// 取得空中高速下砸中的懲罰干擾氣泡（亮白閃爍）
inline std::string formatFallingGarbageCell() {
    return "\033[97m[@]\033[0m";
}

#endif
