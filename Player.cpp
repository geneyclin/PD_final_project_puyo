#include "Player.h"
#include "Utils.h"
#include <sstream>

Player::Player(const std::string& n, int initialHp)
    : Character(n, initialHp),
      next1Axis(PUYO_RED), next1Child(PUYO_BLUE),
      next2Axis(PUYO_GREEN), next2Child(PUYO_YELLOW),
      colorSeed(1), garbageSeed(2),
      wins(0), score(0), bestRoundScore(0),
      currentChain(0), maxChain(0),
      leftoverPoints(0), outgoingAttack(0), garbageToSpawn(0),
      allClearBonus(false),
      state(PLAYER_STATE_FALLING), tickCounter(0),
      dropInterval(12), stateTimer(0),
      statusText(""), statusTimer(0),
      remoteMirrorMode(false) {
    for (int r = 0; r < BOARD_ROWS; r++) {
        for (int c = 0; c < BOARD_COLS; c++) {
            remoteGrid[r][c] = '0';
        }
    }
}

void Player::resetForMatch(int matchLives) {
    setHealth(matchLives);
    wins = 0;
    bestRoundScore = 0;
    maxChain = 0;
}

int Player::nextRandomColor() {
    colorSeed = colorSeed * 1103515245u + 12345u;
    int val = static_cast<int>((colorSeed / 65536u) % 4u);
    return PUYO_RED + val;
}

void Player::resetForRound(unsigned int sharedSeed) {
    board.clear();
    clearPendingNuisance();

    colorSeed = sharedSeed;
    garbageSeed = sharedSeed ^ 0x5A5A5A5Au;

    score = 0;
    currentChain = 0;
    leftoverPoints = 0;
    outgoingAttack = 0;
    garbageToSpawn = 0;
    allClearBonus = false;

    next1Axis = nextRandomColor();
    next1Child = nextRandomColor();
    next2Axis = nextRandomColor();
    next2Child = nextRandomColor();

    spawnNextPair();

    state = PLAYER_STATE_FALLING;
    tickCounter = 0;
    stateTimer = 0;
    statusText = "";
    statusTimer = 0;
}

void Player::spawnNextPair() {
    currentPair.spawn(next1Axis, next1Child);
    next1Axis = next2Axis;
    next1Child = next2Child;
    next2Axis = nextRandomColor();
    next2Child = nextRandomColor();
}

void Player::lockCurrentPair() {
    currentPair.lockToBoard(board);
    currentChain = 0;
    tickCounter = 0;

    // 進入逐格重力掉落狀態（若水平放置有一半懸空，會看到該顆氣泡一格一格落到底）
    state = PLAYER_STATE_GRAVITY;
    stateTimer = 0;
}

void Player::attack(Character& target) {
    if (outgoingAttack <= 0) {
        return;
    }

    int beforePending = getPendingNuisance();
    int remaining = offsetNuisance(outgoingAttack);

    if (beforePending > 0) {
        if (remaining > 0) {
            statusText = intToString(currentChain) + " 連鎖! 相殺+反擊+" + intToString(remaining);
        } else {
            statusText = intToString(currentChain) + " 連鎖! 相殺抵銷!";
        }
        statusTimer = 24;
    }

    if (remaining > 0) {
        target.addPendingNuisance(remaining);
    }

    outgoingAttack = 0;
}

void Player::moveLeft() {
    if (state == PLAYER_STATE_FALLING) {
        currentPair.moveLeft(board);
    }
}

void Player::moveRight() {
    if (state == PLAYER_STATE_FALLING) {
        currentPair.moveRight(board);
    }
}

void Player::rotateCW() {
    if (state == PLAYER_STATE_FALLING) {
        currentPair.rotateClockwise(board);
    }
}

void Player::rotateCCW() {
    if (state == PLAYER_STATE_FALLING) {
        currentPair.rotateCounterClockwise(board);
    }
}

void Player::softDrop() {
    if (state == PLAYER_STATE_FALLING) {
        if (currentPair.moveDown(board)) {
            score += 1;
            bestRoundScore = getMax(bestRoundScore, score);
            tickCounter = 0;
        } else {
            lockCurrentPair();
        }
    }
}

void Player::updateTick(Character& opponent, bool opponentIsChaining) {
    if (statusTimer > 0) {
        statusTimer--;
        if (statusTimer == 0) {
            statusText = "";
        }
    }

    if (state == PLAYER_STATE_TOPPED_OUT) {
        return;
    }

    // 狀態 1：控制落下中的氣泡
    if (state == PLAYER_STATE_FALLING) {
        tickCounter++;
        if (tickCounter >= dropInterval) {
            tickCounter = 0;
            if (!currentPair.moveDown(board)) {
                lockCurrentPair();
            }
        }
        return;
    }

    // 狀態 2：懸空氣泡逐格掉落動畫（每幀往下掉 1 格，全部落地後才檢查消除）
    if (state == PLAYER_STATE_GRAVITY) {
        if (stateTimer > 0) {
            stateTimer--;
            return;
        }

        bool moved = board.stepGravityOneRow();
        if (!moved) {
            // 全部氣泡已落定，進入消除判定
            state = PLAYER_STATE_CHECK_MATCH;
            stateTimer = 2;
        }
        return;
    }

    // 狀態 3：檢查是否有 4 顆以上同色相連可消除
    if (state == PLAYER_STATE_CHECK_MATCH) {
        if (stateTimer > 0) {
            stateTimer--;
            return;
        }

        int stepScore = 0;
        bool isAllClear = false;
        int cleared = board.clearMatches(currentChain + 1, stepScore, isAllClear);

        if (cleared > 0) {
            currentChain++;
            maxChain = getMax(maxChain, currentChain);
            score += stepScore;
            bestRoundScore = getMax(bestRoundScore, score);

            int attackScore = stepScore;
            if (allClearBonus) {
                attackScore += 2100;
                allClearBonus = false;
            }

            int totalPoints = attackScore + leftoverPoints;
            int generatedGarbage = totalPoints / 70;
            leftoverPoints = totalPoints % 70;

            statusText = intToString(currentChain) + " CHAIN! (+" + intToString(generatedGarbage) + ")";
            statusTimer = 24;

            if (generatedGarbage > 0) {
                outgoingAttack = generatedGarbage;
                this->attack(opponent);
            }

            if (isAllClear) {
                allClearBonus = true;
                statusText = "ALL CLEAR!! " + statusText;
                statusTimer = 30;
            }

            // 消除後短暫停頓 5 幀讓玩家看清楚消除位置，接著上方氣泡逐格掉落
            state = PLAYER_STATE_GRAVITY;
            stateTimer = 5;
        } else {
            // 連鎖結束：檢查是否有待落下的懲罰干擾氣泡（且對手不在連鎖中）
            currentChain = 0;

            if (getPendingNuisance() > 0 && !opponentIsChaining) {
                int dropTotal = clampValue(getPendingNuisance(), 0, 30);
                pendingNuisance -= dropTotal;
                garbageToSpawn = dropTotal;

                // 先在頂端生成第一排並推進一格，讓第一幀就在盤面頂端看到干擾氣泡出現
                int firstBatch = (garbageToSpawn >= BOARD_COLS) ? BOARD_COLS : garbageToSpawn;
                board.spawnGarbageRow(firstBatch, garbageSeed);
                garbageToSpawn -= firstBatch;
                board.stepGravityOneRow();

                statusText = "警告! 懲罰氣泡下砸 (-" + intToString(dropTotal) + ")!";
                statusTimer = 30;

                state = PLAYER_STATE_GARBAGE_FALL;
                stateTimer = 0;
                return;
            }

            if (board.isToppedOut()) {
                state = PLAYER_STATE_TOPPED_OUT;
                statusText = "TOP OUT! 敗北";
                statusTimer = 999;
            } else {
                spawnNextPair();
                state = PLAYER_STATE_FALLING;
                tickCounter = 0;
            }
        }
        return;
    }

    // 狀態 4：懲罰干擾氣泡由上往下逐格砸落動畫
    if (state == PLAYER_STATE_GARBAGE_FALL) {
        // 若所有干擾氣泡皆已著地，進行短暫震撼停頓後恢復出牌或判定敗北
        if (stateTimer > 0) {
            stateTimer--;
            if (stateTimer == 0) {
                if (board.isToppedOut()) {
                    state = PLAYER_STATE_TOPPED_OUT;
                    statusText = "TOP OUT! 敗北";
                    statusTimer = 999;
                } else {
                    spawnNextPair();
                    state = PLAYER_STATE_FALLING;
                    tickCounter = 0;
                }
            }
            return;
        }

        // 讓已在空中的干擾氣泡往下掉一格
        bool moved = board.stepGravityOneRow();

        // 若還有尚未進場的干擾氣泡，持續從第 0 列往下一排一排補入，形成連續瀑布下砸效果
        if (garbageToSpawn > 0) {
            int batch = (garbageToSpawn >= BOARD_COLS) ? BOARD_COLS : garbageToSpawn;
            board.spawnGarbageRow(batch, garbageSeed);
            garbageToSpawn -= batch;
            moved = true;
        }

        // 當全部干擾氣泡都撞擊底部或既有氣泡堆停止移動時，觸發著地停頓
        if (!moved && garbageToSpawn == 0) {
            statusText = "咚!! 干擾氣泡著地!";
            statusTimer = 14;
            stateTimer = 3;
        }
    }
}

bool Player::isChaining() const {
    return (state == PLAYER_STATE_GRAVITY || state == PLAYER_STATE_CHECK_MATCH) && (currentChain > 0);
}

bool Player::isFallingGarbage() const {
    return state == PLAYER_STATE_GARBAGE_FALL;
}

bool Player::isToppedOut() const {
    return state == PLAYER_STATE_TOPPED_OUT;
}

int Player::getWins() const {
    return wins;
}

void Player::addWin() {
    wins++;
}

int Player::getScore() const {
    return score;
}

int Player::getBestRoundScore() const {
    return bestRoundScore;
}

int Player::getCurrentChain() const {
    return currentChain;
}

int Player::getMaxChain() const {
    return maxChain;
}

std::string Player::getStatusText() const {
    return statusText;
}

int Player::getNext1Axis() const {
    return next1Axis;
}

int Player::getNext1Child() const {
    return next1Child;
}

int Player::getNext2Axis() const {
    return next2Axis;
}

int Player::getNext2Child() const {
    return next2Child;
}

std::string Player::renderCell(int r, int c) const {
    if (remoteMirrorMode) {
        char code = remoteGrid[r][c];
        if (code == 'a') return "\033[91m{R}\033[0m";
        if (code == 'b') return "\033[92m{G}\033[0m";
        if (code == 'c') return "\033[96m{B}\033[0m";
        if (code == 'd') return "\033[93m{Y}\033[0m";
        if (code == '6') return "\033[97m[@]\033[0m";
        int color = (code >= '0' && code <= '5') ? (code - '0') : PUYO_EMPTY;
        return formatPuyoCell(color, r == DEATH_ROW && c == DEATH_COL);
    }

    Position target(r, c);

    if (state == PLAYER_STATE_FALLING) {
        if (target == currentPair.getAxisPos()) {
            int color = currentPair.getAxisColor();
            if (color == PUYO_RED)    return "\033[91m{R}\033[0m";
            if (color == PUYO_GREEN)  return "\033[92m{G}\033[0m";
            if (color == PUYO_BLUE)   return "\033[96m{B}\033[0m";
            if (color == PUYO_YELLOW) return "\033[93m{Y}\033[0m";
        }
        if (target == currentPair.getChildPos()) {
            return formatPuyoCell(currentPair.getChildColor(), false);
        }
    }

    int cellColor = board.getCell(r, c);
    // 當處於懲罰氣泡下砸動畫時，下方仍有空位的下墜中干擾氣泡顯示亮白色，著地後轉為暗灰色
    if (cellColor == PUYO_GARBAGE && state == PLAYER_STATE_GARBAGE_FALL && stateTimer == 0) {
        bool stillAirborne = false;
        for (int checkR = r + 1; checkR < BOARD_ROWS; checkR++) {
            if (board.getCell(checkR, c) == PUYO_EMPTY) {
                stillAirborne = true;
                break;
            }
        }
        if (stillAirborne) {
            return "\033[97m[@]\033[0m";
        }
    }

    bool isDeathMark = (r == DEATH_ROW && c == DEATH_COL);
    return formatPuyoCell(cellColor, isDeathMark);
}

void Player::setRemoteMirrorMode(bool enabled) {
    remoteMirrorMode = enabled;
}

void Player::setCustomStatus(const std::string& msg, int ticks) {
    statusText = msg;
    statusTimer = ticks;
}

std::string Player::serializeSnapshot() const {
    std::string cells = "";
    for (int r = 1; r < BOARD_ROWS; r++) {
        for (int c = 0; c < BOARD_COLS; c++) {
            Position target(r, c);
            char code = '0' + static_cast<char>(board.getCell(r, c));

            if (state == PLAYER_STATE_FALLING) {
                if (target == currentPair.getAxisPos()) {
                    code = static_cast<char>('a' + (currentPair.getAxisColor() - PUYO_RED));
                } else if (target == currentPair.getChildPos()) {
                    code = static_cast<char>('0' + currentPair.getChildColor());
                }
            } else if (code == '5' && state == PLAYER_STATE_GARBAGE_FALL && stateTimer == 0) {
                for (int checkR = r + 1; checkR < BOARD_ROWS; checkR++) {
                    if (board.getCell(checkR, c) == PUYO_EMPTY) {
                        code = '6';
                        break;
                    }
                }
            }
            cells += code;
        }
    }

    std::ostringstream oss;
    oss << cells << " "
        << score << " "
        << wins << " "
        << getHealth() << " "
        << maxChain << " "
        << currentChain << " "
        << getPendingNuisance() << " "
        << next1Axis << " "
        << next1Child << " "
        << next2Axis << " "
        << next2Child << " "
        << state;
    return oss.str();
}

void Player::applyRemoteSnapshot(const std::string& snapshotLine) {
    std::istringstream iss(snapshotLine);
    std::string cells;
    int rScore = 0, rWins = 0, rHp = 0, rMaxChain = 0, rCurChain = 0;
    int rPending = 0, n1a = 1, n1c = 1, n2a = 1, n2c = 1, rState = 0;

    if (!(iss >> cells >> rScore >> rWins >> rHp >> rMaxChain >> rCurChain
              >> rPending >> n1a >> n1c >> n2a >> n2c >> rState)) {
        return;
    }

    if (static_cast<int>(cells.length()) == (BOARD_ROWS - 1) * BOARD_COLS) {
        int idx = 0;
        for (int r = 1; r < BOARD_ROWS; r++) {
            for (int c = 0; c < BOARD_COLS; c++) {
                remoteGrid[r][c] = cells[idx++];
            }
        }
    }

    score = rScore;
    bestRoundScore = getMax(bestRoundScore, score);
    wins = rWins;
    setHealth(rHp);
    maxChain = rMaxChain;
    currentChain = rCurChain;
    pendingNuisance = rPending;
    next1Axis = n1a;
    next1Child = n1c;
    next2Axis = n2a;
    next2Child = n2c;
    state = rState;

    if (currentChain > 0) {
        statusText = intToString(currentChain) + " CHAIN!";
        statusTimer = 10;
    } else if (state == PLAYER_STATE_GARBAGE_FALL) {
        statusText = "懲罰氣泡下砸中!";
        statusTimer = 10;
    } else if (state == PLAYER_STATE_TOPPED_OUT) {
        statusText = "TOP OUT! 敗北";
        statusTimer = 999;
    }
}

