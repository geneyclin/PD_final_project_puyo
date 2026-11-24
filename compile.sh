#!/usr/bin/env bash
set -e
echo "[1/2] Compiling Puyo Puyo Client (./puyo)..."
g++ -std=c++11 -Wall -Wextra -O2 main.cpp Platform.cpp Network.cpp Character.cpp Player.cpp Enemy.cpp Account.cpp Board.cpp PuyoPair.cpp OnlineClient.cpp Game.cpp -o puyo
echo "[2/2] Compiling World Server (./server)..."
g++ -std=c++11 -Wall -Wextra -O2 server.cpp Platform.cpp Network.cpp Account.cpp -o server
echo "Build succeeded! Generated ./puyo and ./server"
