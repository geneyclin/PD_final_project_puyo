#include "Enemy.h"

Enemy::Enemy(const std::string& n, int hp)
    : Character(n, hp), attackPower(0) {}

void Enemy::setAttackPower(int power) {
    attackPower = power;
}

void Enemy::attack(Character& target) {
    if (attackPower <= 0) {
        return;
    }
    int remaining = offsetNuisance(attackPower);
    if (remaining > 0) {
        target.addPendingNuisance(remaining);
    }
    attackPower = 0;
}
