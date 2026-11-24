#include "Account.h"
#include "Utils.h"

Account::Account()
    : username(""), password(""), wins(0), losses(0), bestChain(0), highScore(0) {}

Account::Account(const std::string& user, const std::string& pass)
    : username(user), password(pass), wins(0), losses(0), bestChain(0), highScore(0) {}

Account::Account(const std::string& user, const std::string& pass,
                 int w, int l, int chain, int score)
    : username(user), password(pass), wins(w), losses(l), bestChain(chain), highScore(score) {}

std::string Account::getUsername() const {
    return username;
}

std::string Account::getPassword() const {
    return password;
}

bool Account::checkPassword(const std::string& inputPass) const {
    return password == inputPass;
}

int Account::getWins() const {
    return wins;
}

int Account::getLosses() const {
    return losses;
}

int Account::getBestChain() const {
    return bestChain;
}

int Account::getHighScore() const {
    return highScore;
}

void Account::recordMatch(bool isWinner, int matchMaxChain, int matchHighScore) {
    if (isWinner) {
        wins++;
    } else {
        losses++;
    }
    bestChain = getMax(bestChain, matchMaxChain);
    highScore = getMax(highScore, matchHighScore);
}

bool Account::operator>(const Account& other) const {
    if (wins != other.wins) {
        return wins > other.wins;
    }
    if (bestChain != other.bestChain) {
        return bestChain > other.bestChain;
    }
    return highScore > other.highScore;
}

std::ostream& operator<<(std::ostream& os, const Account& acc) {
    os << padRight(acc.getUsername(), 14)
       << " | 戰績: " << acc.getWins() << " 勝 " << acc.getLosses() << " 敗"
       << " | 最高連鎖: " << acc.getBestChain()
       << " | 單局最高分: " << acc.getHighScore();
    return os;
}
