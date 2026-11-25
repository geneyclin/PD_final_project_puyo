#ifndef UTILS_H
#define UTILS_H

#include <string>
#include <sstream>

// 將整數轉為字串（相容所有舊版與新版 MinGW 編譯器）
inline std::string intToString(int value) {
    std::ostringstream oss;
    oss << value;
    return oss.str();
}

// 檢查字串是否只包含可見的 ASCII 字元（不含空白與中文）
// 帳號與密碼會以空白分隔寫入檔案／網路封包，因此必須符合此規則
inline bool isPlainToken(const std::string& text) {
    for (std::string::size_type i = 0; i < text.length(); i++) {
        unsigned char ch = static_cast<unsigned char>(text[i]);
        if (ch < 33 || ch > 126) {
            return false;
        }
    }
    return !text.empty();
}

// ==========================================
// 函數樣板 (Template) - 課程指定 C++ 技能之一
// ==========================================

// 將數值限制在 [minVal, maxVal] 範圍內
template <typename T>
T clampValue(T val, T minVal, T maxVal) {
    if (val < minVal) {
        return minVal;
    }
    if (val > maxVal) {
        return maxVal;
    }
    return val;
}

// 回傳兩者中的較大值
template <typename T>
T getMax(T a, T b) {
    if (a > b) {
        return a;
    }
    return b;
}

// ==========================================
// 終端機 ANSI 顏色輔助函式
// ==========================================
inline std::string getResetColor() {
    return "\033[0m";
}

// 計算 UTF-8 字串在終端機上的顯示寬度（英數 1 格、中文字 2 格）
inline int getDisplayWidth(const std::string& text) {
    int width = 0;
    int i = 0;
    int len = static_cast<int>(text.length());
    while (i < len) {
        unsigned char ch = static_cast<unsigned char>(text[i]);
        if (ch == '\033') {
            // 略過 ANSI 顏色控制碼 \033[...m
            while (i < len && text[i] != 'm') {
                i++;
            }
            i++;
        } else if (ch < 128) {
            width += 1;
            i += 1;
        } else if ((ch & 0xE0) == 0xC0) {
            width += 2;
            i += 2;
        } else if ((ch & 0xF0) == 0xE0) {
            width += 2;
            i += 3;
        } else {
            width += 2;
            i += 4;
        }
    }
    return width;
}

// 將字串補空白至指定顯示寬度，確保左右雙人畫面對齊
inline std::string padRight(const std::string& text, int targetWidth) {
    int currentWidth = getDisplayWidth(text);
    if (currentWidth >= targetWidth) {
        return text;
    }
    return text + std::string(targetWidth - currentWidth, ' ');
}

#endif
