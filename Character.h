#ifndef CHARACTER_H
#define CHARACTER_H

#include <string>

// =========================================================
// 角色基礎類別 (Character) - 課程指定純粹抽象類別 (Pure Abstract Class)
// 展示技能：Inheritance（繼承）與 Polymorphism（多型）
// =========================================================
class Character {
protected:
    std::string name;
    int health;          // 雙人對戰中的剩餘局數生命值（每輸一局扣 1 點）
    int pendingNuisance; // 預告區等待落下的干擾氣泡數量

public:
    Character(const std::string& n, int hp);
    virtual ~Character();

    std::string getName() const;
    void setName(const std::string& n);

    int getHealth() const;
    void setHealth(int hp);
    void loseHealth(int amount);

    int getPendingNuisance() const;
    void addPendingNuisance(int amount);
    void clearPendingNuisance();

    // 抵銷（相殺）預告區的干擾氣泡，回傳抵銷後剩餘可送給對手的攻擊量
    int offsetNuisance(int attackPower);

    // 純虛擬函式：對目標角色發動干擾氣泡攻擊
    virtual void attack(Character& target) = 0;
};

#endif
