#include "Board.h"
#include "Utils.h"
#include <stdexcept>

// Puyo Puyo eSports 標準計分參數表
const int CHAIN_POWER_TABLE[20] = {
    0, 0, 8, 16, 32, 64, 96, 128, 160, 192,
    224, 256, 288, 320, 352, 384, 416, 448, 480, 512
};

const int COLOR_BONUS_TABLE[5] = {0, 0, 3, 6, 12};

Board::Board() {
    clear();
}

void Board::clear() {
    for (int r = 0; r < BOARD_ROWS; r++) {
        for (int c = 0; c < BOARD_COLS; c++) {
            grid[r][c] = PUYO_EMPTY;
        }
    }
}

bool Board::isInside(const Position& pos) const {
    return pos.row >= 0 && pos.row < BOARD_ROWS &&
           pos.col >= 0 && pos.col < BOARD_COLS;
}

bool Board::isEmpty(const Position& pos) const {
    if (!isInside(pos)) {
        return false;
    }
    return grid[pos.row][pos.col] == PUYO_EMPTY;
}

int Board::getCell(int r, int c) const {
    if (r < 0 || r >= BOARD_ROWS || c < 0 || c >= BOARD_COLS) {
        throw std::out_of_range("Board::getCell 座標超出盤面範圍");
    }
    return grid[r][c];
}

void Board::setCell(int r, int c, int color) {
    if (r < 0 || r >= BOARD_ROWS || c < 0 || c >= BOARD_COLS) {
        throw std::out_of_range("Board::setCell 座標超出盤面範圍");
    }
    grid[r][c] = color;
}

bool Board::stepGravityOneRow() {
    bool moved = false;
    // 由下而上掃描，讓每顆下方為空的氣泡同步往下掉一格，呈現真實掉落動畫
    for (int c = 0; c < BOARD_COLS; c++) {
        for (int r = BOARD_ROWS - 2; r >= 0; r--) {
            if (grid[r][c] != PUYO_EMPTY && grid[r + 1][c] == PUYO_EMPTY) {
                grid[r + 1][c] = grid[r][c];
                grid[r][c] = PUYO_EMPTY;
                moved = true;
            }
        }
    }
    return moved;
}

bool Board::applyGravity() {
    bool anyMoved = false;
    while (stepGravityOneRow()) {
        anyMoved = true;
    }
    return anyMoved;
}

void Board::collectConnected(Position pos, int targetColor,
                             bool visited[BOARD_ROWS][BOARD_COLS],
                             std::vector<Position>& group) const {
    // 第 0 列為隱藏緩衝列，不參與消除判定
    if (pos.row < 1 || pos.row >= BOARD_ROWS || pos.col < 0 || pos.col >= BOARD_COLS) {
        return;
    }
    if (visited[pos.row][pos.col]) {
        return;
    }
    if (grid[pos.row][pos.col] != targetColor) {
        return;
    }

    visited[pos.row][pos.col] = true;
    group.push_back(pos);

    Position dirs[4] = {
        Position(-1, 0),
        Position(1, 0),
        Position(0, -1),
        Position(0, 1)
    };

    for (int d = 0; d < 4; d++) {
        Position nextPos = pos + dirs[d];
        collectConnected(nextPos, targetColor, visited, group);
    }
}

int Board::clearMatches(int chainNumber, int& stepScore, bool& isAllClear) {
    stepScore = 0;
    isAllClear = false;

    bool visited[BOARD_ROWS][BOARD_COLS];
    for (int r = 0; r < BOARD_ROWS; r++) {
        for (int c = 0; c < BOARD_COLS; c++) {
            visited[r][c] = false;
        }
    }

    std::vector<Position> toClear;
    bool colorUsed[5] = {false, false, false, false, false};
    int groupBonusSum = 0;
    int totalCleared = 0;

    for (int r = 1; r < BOARD_ROWS; r++) {
        for (int c = 0; c < BOARD_COLS; c++) {
            int color = grid[r][c];
            if (color >= PUYO_RED && color <= PUYO_YELLOW && !visited[r][c]) {
                std::vector<Position> group;
                collectConnected(Position(r, c), color, visited, group);

                int groupSize = static_cast<int>(group.size());
                if (groupSize >= 4) {
                    totalCleared += groupSize;
                    colorUsed[color] = true;

                    if (groupSize == 4) {
                        groupBonusSum += 0;
                    } else if (groupSize >= 11) {
                        groupBonusSum += 10;
                    } else {
                        groupBonusSum += (groupSize - 3);
                    }

                    for (int i = 0; i < groupSize; i++) {
                        toClear.push_back(group[i]);
                    }
                }
            }
        }
    }

    if (totalCleared == 0) {
        return 0;
    }

    Position dirs[4] = {
        Position(-1, 0),
        Position(1, 0),
        Position(0, -1),
        Position(0, 1)
    };

    for (int i = 0; i < static_cast<int>(toClear.size()); i++) {
        Position p = toClear[i];
        grid[p.row][p.col] = PUYO_EMPTY;

        for (int d = 0; d < 4; d++) {
            Position np = p + dirs[d];
            if (np.row >= 1 && np.row < BOARD_ROWS && np.col >= 0 && np.col < BOARD_COLS) {
                if (grid[np.row][np.col] == PUYO_GARBAGE) {
                    grid[np.row][np.col] = PUYO_EMPTY;
                }
            }
        }
    }

    int colorCount = 0;
    for (int c = PUYO_RED; c <= PUYO_YELLOW; c++) {
        if (colorUsed[c]) {
            colorCount++;
        }
    }

    int chainIndex = clampValue(chainNumber, 1, 19);
    int chainPower = CHAIN_POWER_TABLE[chainIndex];
    int colorBonus = COLOR_BONUS_TABLE[clampValue(colorCount, 1, 4)];

    int totalBonus = clampValue(chainPower + colorBonus + groupBonusSum, 1, 999);
    stepScore = 10 * totalCleared * totalBonus;

    isAllClear = true;
    for (int r = 1; r < BOARD_ROWS; r++) {
        for (int c = 0; c < BOARD_COLS; c++) {
            if (grid[r][c] != PUYO_EMPTY) {
                isAllClear = false;
                break;
            }
        }
        if (!isAllClear) {
            break;
        }
    }

    return totalCleared;
}

void Board::spawnGarbageRow(int count, unsigned int& rngState) {
    int batch = clampValue(count, 0, BOARD_COLS);
    if (batch <= 0) {
        return;
    }

    int cols[BOARD_COLS] = {0, 1, 2, 3, 4, 5};

    // 若未滿一整列（少於 6 顆），隨機打亂欄位順序挑選落點
    if (batch < BOARD_COLS) {
        for (int i = BOARD_COLS - 1; i > 0; i--) {
            rngState = rngState * 1103515245u + 12345u;
            int j = static_cast<int>((rngState / 65536u) % static_cast<unsigned int>(i + 1));
            int temp = cols[i];
            cols[i] = cols[j];
            cols[j] = temp;
        }
    }

    for (int i = 0; i < batch; i++) {
        int col = cols[i];
        if (grid[0][col] == PUYO_EMPTY) {
            grid[0][col] = PUYO_GARBAGE;
        }
    }
}

bool Board::isToppedOut() const {
    return grid[DEATH_ROW][DEATH_COL] != PUYO_EMPTY;
}
