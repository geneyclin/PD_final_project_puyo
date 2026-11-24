#include "PuyoPair.h"

// 子氣泡相對於軸心氣泡的四個方向偏移量：0=上, 1=右, 2=下, 3=左
const Position DIR_OFFSETS[4] = {
    Position(-1, 0),
    Position(0, 1),
    Position(1, 0),
    Position(0, -1)
};

PuyoPair::PuyoPair()
    : axisPos(1, 2), axisColor(PUYO_RED), childColor(PUYO_BLUE), dir(0) {}

PuyoPair::PuyoPair(int aColor, int cColor)
    : axisPos(1, 2), axisColor(aColor), childColor(cColor), dir(0) {}

void PuyoPair::spawn(int aColor, int cColor) {
    axisPos = Position(1, 2); // 生成於可視最上列、左起第 3 欄
    axisColor = aColor;
    childColor = cColor;
    dir = 0; // 子氣泡預設在軸心上方 (0, 2)
}

Position PuyoPair::getAxisPos() const {
    return axisPos;
}

Position PuyoPair::getChildPos() const {
    return axisPos + DIR_OFFSETS[dir];
}

int PuyoPair::getAxisColor() const {
    return axisColor;
}

int PuyoPair::getChildColor() const {
    return childColor;
}

bool PuyoPair::canPlace(Position testAxis, int testDir, const Board& board) const {
    Position testChild = testAxis + DIR_OFFSETS[testDir];
    return board.isEmpty(testAxis) && board.isEmpty(testChild);
}

bool PuyoPair::moveLeft(const Board& board) {
    Position nextAxis = axisPos + Position(0, -1);
    if (canPlace(nextAxis, dir, board)) {
        axisPos = nextAxis;
        return true;
    }
    return false;
}

bool PuyoPair::moveRight(const Board& board) {
    Position nextAxis = axisPos + Position(0, 1);
    if (canPlace(nextAxis, dir, board)) {
        axisPos = nextAxis;
        return true;
    }
    return false;
}

bool PuyoPair::moveDown(const Board& board) {
    Position nextAxis = axisPos + Position(1, 0);
    if (canPlace(nextAxis, dir, board)) {
        axisPos = nextAxis;
        return true;
    }
    return false;
}

void PuyoPair::rotate(int delta, const Board& board) {
    int newDir = (dir + delta) % 4;

    // 1. 一般旋轉：目標位置為空則直接旋轉
    if (canPlace(axisPos, newDir, board)) {
        dir = newDir;
        return;
    }

    // 2. 牆踢 (Wall Kick)：若向右旋轉撞牆，嘗試將軸心往左推一格
    if (newDir == 1) {
        Position kickLeft = axisPos + Position(0, -1);
        if (canPlace(kickLeft, newDir, board)) {
            axisPos = kickLeft;
            dir = newDir;
            return;
        }
    }

    // 3. 牆踢 (Wall Kick)：若向左旋轉撞牆，嘗試將軸心往右推一格
    if (newDir == 3) {
        Position kickRight = axisPos + Position(0, 1);
        if (canPlace(kickRight, newDir, board)) {
            axisPos = kickRight;
            dir = newDir;
            return;
        }
    }

    // 4. 地面踢 (Floor Kick)：若向下旋轉撞到底部或下方氣泡，嘗試將軸心往上提一格
    if (newDir == 2) {
        Position kickUp = axisPos + Position(-1, 0);
        if (canPlace(kickUp, newDir, board)) {
            axisPos = kickUp;
            dir = newDir;
            return;
        }
    }

    // 5. 夾縫翻轉 (Quick Turn)：左右皆被堵住時，允許上下直接對調
    if (dir == 0 || dir == 2) {
        int flipDir = (dir + 2) % 4;
        if (canPlace(axisPos, flipDir, board)) {
            dir = flipDir;
            return;
        }
        Position kickUp = axisPos + Position(-1, 0);
        if (canPlace(kickUp, flipDir, board)) {
            axisPos = kickUp;
            dir = flipDir;
            return;
        }
    }
}

void PuyoPair::rotateClockwise(const Board& board) {
    rotate(1, board);
}

void PuyoPair::rotateCounterClockwise(const Board& board) {
    rotate(3, board);
}

void PuyoPair::lockToBoard(Board& board) const {
    Position cPos = getChildPos();
    if (board.isInside(axisPos)) {
        board.setCell(axisPos.row, axisPos.col, axisColor);
    }
    if (board.isInside(cPos)) {
        board.setCell(cPos.row, cPos.col, childColor);
    }
}
