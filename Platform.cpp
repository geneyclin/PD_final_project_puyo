#include "Platform.h"
#include <iostream>
#include <cstdlib>

#ifdef _WIN32
// =========================================================
// Windows 平台實作 (<windows.h> + <conio.h>)
// =========================================================
#include <conio.h>
#include <windows.h>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

void platformInitConsole() {
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);

    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD dwMode = 0;
        if (GetConsoleMode(hOut, &dwMode)) {
            dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            SetConsoleMode(hOut, dwMode);
        }
    }
}

void platformRestoreConsole() {
    platformSetCursorVisible(true);
}

void platformEnterRawInput() {
    platformFlushInput();
}

void platformLeaveRawInput() {
    platformFlushInput();
}

void platformFlushInput() {
    while (_kbhit()) {
        _getch();
    }
}

int platformPollKey() {
    if (!_kbhit()) {
        return KEY_NONE;
    }

    int ch = _getch();
    if (ch == 0 || ch == 224) {
        int code = _getch();
        if (code == 72) return KEY_UP;
        if (code == 80) return KEY_DOWN;
        if (code == 75) return KEY_LEFT;
        if (code == 77) return KEY_RIGHT;
        return KEY_NONE;
    }

    if (ch == 13 || ch == 10) return KEY_ENTER;
    if (ch == 8 || ch == 127) return KEY_BACKSPACE;
    if (ch == 27)             return KEY_ESC;
    return ch;
}

int platformWaitKey() {
    while (true) {
        int ch = _getch();
        if (ch == 0 || ch == 224) {
            int code = _getch();
            if (code == 72) return KEY_UP;
            if (code == 80) return KEY_DOWN;
            if (code == 75) return KEY_LEFT;
            if (code == 77) return KEY_RIGHT;
            continue;
        }
        if (ch == 13 || ch == 10) return KEY_ENTER;
        if (ch == 8 || ch == 127) return KEY_BACKSPACE;
        if (ch == 27)             return KEY_ESC;
        return ch;
    }
}

bool platformIsSoftDropHeld(int playerNumber) {
    if (playerNumber == 1) {
        return (GetAsyncKeyState('S') & 0x8000) != 0;
    }
    if (playerNumber == 2) {
        return (GetAsyncKeyState(VK_DOWN) & 0x8000) != 0;
    }
    return false;
}

void platformSleepMs(int milliseconds) {
    if (milliseconds > 0) {
        Sleep(static_cast<DWORD>(milliseconds));
    }
}

void platformClearScreen() {
    std::system("cls");
}

void platformMoveCursorHome() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD homePos = {0, 0};
    SetConsoleCursorPosition(hOut, homePos);
}

void platformSetCursorVisible(bool visible) {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO cursorInfo;
    if (GetConsoleCursorInfo(hOut, &cursorInfo)) {
        cursorInfo.bVisible = visible ? TRUE : FALSE;
        SetConsoleCursorInfo(hOut, &cursorInfo);
    }
}

#else
// =========================================================
// Linux / macOS (POSIX) 平台實作 (<termios.h> + <sys/select.h>)
// =========================================================
#include <unistd.h>
#include <termios.h>
#include <sys/select.h>
#include <csignal>

static struct termios g_origTermios;
static bool g_termiosSaved = false;
static bool g_inRawMode    = false;

static void handleSignalExit(int sig) {
    (void)sig;
    platformRestoreConsole();
    std::cout << "\n";
    std::_Exit(0);
}

void platformInitConsole() {
    if (!g_termiosSaved) {
        if (tcgetattr(STDIN_FILENO, &g_origTermios) == 0) {
            g_termiosSaved = true;
            std::atexit(platformRestoreConsole);
        }
    }
    std::signal(SIGINT, handleSignalExit);
    std::signal(SIGTERM, handleSignalExit);
}

void platformRestoreConsole() {
    if (g_termiosSaved && g_inRawMode) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_origTermios);
        g_inRawMode = false;
    }
    platformSetCursorVisible(true);
}

void platformEnterRawInput() {
    if (!g_termiosSaved) {
        platformInitConsole();
    }
    if (g_termiosSaved && !g_inRawMode) {
        struct termios raw = g_origTermios;
        // 關閉行緩衝 (ICANON) 與字元回顯 (ECHO)，讓按鍵即時送達程式
        raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
        raw.c_cc[VMIN]  = 0;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
        g_inRawMode = true;
    }
}

void platformLeaveRawInput() {
    if (g_termiosSaved && g_inRawMode) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_origTermios);
        g_inRawMode = false;
    }
}

static bool hasPendingByte(int waitMicroseconds) {
    fd_set readSet;
    FD_ZERO(&readSet);
    FD_SET(STDIN_FILENO, &readSet);

    struct timeval tv;
    tv.tv_sec  = 0;
    tv.tv_usec = waitMicroseconds;

    int ret = select(STDIN_FILENO + 1, &readSet, NULL, NULL, &tv);
    return ret > 0;
}

void platformFlushInput() {
    unsigned char ch = 0;
    while (hasPendingByte(0)) {
        if (read(STDIN_FILENO, &ch, 1) <= 0) {
            break;
        }
    }
}

int platformPollKey() {
    if (!hasPendingByte(0)) {
        return KEY_NONE;
    }

    unsigned char ch = 0;
    if (read(STDIN_FILENO, &ch, 1) <= 0) {
        return KEY_NONE;
    }

    // 解析 Linux 終端機方向鍵序列：\033 [ A/B/C/D
    if (ch == 27) {
        if (hasPendingByte(5000)) {
            unsigned char seq1 = 0;
            if (read(STDIN_FILENO, &seq1, 1) > 0 && (seq1 == '[' || seq1 == 'O')) {
                if (hasPendingByte(5000)) {
                    unsigned char seq2 = 0;
                    if (read(STDIN_FILENO, &seq2, 1) > 0) {
                        if (seq2 == 'A') return KEY_UP;
                        if (seq2 == 'B') return KEY_DOWN;
                        if (seq2 == 'C') return KEY_RIGHT;
                        if (seq2 == 'D') return KEY_LEFT;
                    }
                }
            }
            return KEY_NONE;
        }
        return KEY_ESC;
    }

    if (ch == '\n' || ch == '\r') return KEY_ENTER;
    if (ch == 127  || ch == 8)    return KEY_BACKSPACE;
    return static_cast<int>(ch);
}

int platformWaitKey() {
    bool wasRaw = g_inRawMode;
    if (!wasRaw) {
        platformEnterRawInput();
    }

    int key = KEY_NONE;
    while (key == KEY_NONE) {
        key = platformPollKey();
        if (key == KEY_NONE) {
            usleep(10000);
        }
    }

    if (!wasRaw) {
        platformLeaveRawInput();
    }
    return key;
}

bool platformIsSoftDropHeld(int playerNumber) {
    (void)playerNumber;
    // Linux 終端機由系統 Key Repeat 自動連續傳送 's' 與 KEY_DOWN 至 platformPollKey()
    return false;
}

void platformSleepMs(int milliseconds) {
    if (milliseconds > 0) {
        usleep(static_cast<useconds_t>(milliseconds) * 1000u);
    }
}

void platformClearScreen() {
    std::cout << "\033[2J\033[H" << std::flush;
}

void platformMoveCursorHome() {
    std::cout << "\033[H" << std::flush;
}

void platformSetCursorVisible(bool visible) {
    if (visible) {
        std::cout << "\033[?25h" << std::flush;
    } else {
        std::cout << "\033[?25l" << std::flush;
    }
}
#endif
