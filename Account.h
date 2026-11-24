#ifndef ACCOUNT_H
#define ACCOUNT_H

#include <iostream>
#include <string>

// =========================================================
// 玩家帳號類別 (Account)
// 管理註冊帳號、密碼驗證與個人生涯戰績（勝敗場、最高連鎖、最高分）
// =========================================================
class Account {
private:
    std::string username;
    std::string password;
    int wins;
    int losses;
    int bestChain;
    int highScore;

public:
    Account();
    Account(const std::string& user, const std::string& pass);
    Account(const std::string& user, const std::string& pass,
            int w, int l, int chain, int score);

    std::string getUsername() const;
    std::string getPassword() const;
    bool checkPassword(const std::string& inputPass) const;

    int getWins() const;
    int getLosses() const;
    int getBestChain() const;
    int getHighScore() const;

    // 完賽後更新該帳號的生涯戰績
    void recordMatch(bool isWinner, int matchMaxChain, int matchHighScore);

    // 重載 > 運算子：用於玩家排行榜排序（先比勝場，再比最高連鎖，最後比最高分）
    bool operator>(const Account& other) const;
};

// 重載 << 運算子：格式化輸出玩家排行榜資訊
std::ostream& operator<<(std::ostream& os, const Account& acc);

#endif
