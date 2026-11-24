#ifndef PLATFORM_H
#define PLATFORM_H

// 跨平台統一按鍵常數（同時相容 Windows 與 Linux / macOS 終端機）
const int KEY_NONE      = 0;
const int KEY_ENTER     = 13;
const int KEY_ESC       = 27;
const int KEY_BACKSPACE = 8;
const int KEY_UP        = 1001;
const int KEY_DOWN      = 1002;
const int KEY_LEFT      = 1003;
const int KEY_RIGHT     = 1004;

// 初始化終端機編碼、ANSI 顏色與中斷訊號保護
void platformInitConsole();

// 還原終端機預設狀態（游標顯示與 Linux termios 輸入模式）
void platformRestoreConsole();

// 進入／離開即時對戰專用的無緩衝按鍵模式（Linux 關閉 ICANON 與 ECHO）
void platformEnterRawInput();
void platformLeaveRawInput();

// 清空終端機輸入緩衝區中殘留的按鍵
void platformFlushInput();

// 非阻塞讀取單一按鍵：若目前無按鍵則回傳 KEY_NONE
int platformPollKey();

// 阻塞等待使用者按下任一按鍵（不回顯字元，適合密碼遮罩與「按任意鍵繼續」）
int platformWaitKey();

// 偵測玩家是否正按住加速落下鍵（Windows 支援硬體長按偵測；Linux 由終端機連發處理）
bool platformIsSoftDropHeld(int playerNumber);

// 跨平台毫秒延遲
void platformSleepMs(int milliseconds);

// 跨平台清空畫面、游標歸位至左上角 (0,0)、隱藏或顯示游標
void platformClearScreen();
void platformMoveCursorHome();
void platformSetCursorVisible(bool visible);

#endif
