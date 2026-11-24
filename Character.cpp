#include "Character.h"

Character::Character(const std::string& n, int hp)
    : name(n), health(hp), pendingNuisance(0) {}

Character::~Character() {}

std::string Character::getName() const {
    return name;
}

void Character::setName(const std::string& n) {
    name = n;
}

int Character::getHealth() const {
    return health;
}

void Character::setHealth(int hp) {
    health = hp;
}

void Character::loseHealth(int amount) {
    health -= amount;
    if (health < 0) {
        health = 0;
    }
}

int Character::getPendingNuisance() const {
    return pendingNuisance;
}

void Character::addPendingNuisance(int amount) {
    if (amount > 0) {
        pendingNuisance += amount;
    }
}

void Character::clearPendingNuisance() {
    pendingNuisance = 0;
}

int Character::offsetNuisance(int attackPower) {
    if (attackPower <= 0) {
        return 0;
    }
    if (pendingNuisance >= attackPower) {
        pendingNuisance -= attackPower;
        return 0;
    }
    int leftover = attackPower - pendingNuisance;
    pendingNuisance = 0;
    return leftover;
}
