#ifndef ENEMY_H
#define ENEMY_H

#include "Character.h"

// 敵方角色類別（繼承自 Character，保留架構供未來擴充單人 AI 對戰使用）
class Enemy : public Character {
private:
    int attackPower;

public:
    Enemy(const std::string& n, int hp);

    void setAttackPower(int power);
    virtual void attack(Character& target);
};

#endif
