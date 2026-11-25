#!/usr/bin/env bash
set -e
echo "[1/2] Configuring (first run downloads FTXUI)..."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
echo "[2/2] Building ./puyo and ./server..."
cmake --build build -j
echo "Build succeeded! Generated ./puyo and ./server"
