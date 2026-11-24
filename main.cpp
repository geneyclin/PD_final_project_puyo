#include <iostream>
#include <exception>
#include "Platform.h"
#include "Network.h"
#include "Game.h"

int main() {
    platformInitConsole();
    netInit();

    try {
        Game game;
        game.run();
    } catch (const std::exception& e) {
        netCleanup();
        platformRestoreConsole();
        std::cerr << "\n[系統嚴重錯誤] " << e.what() << "\n";
        return 1;
    }

    netCleanup();
    platformRestoreConsole();
    return 0;
}
