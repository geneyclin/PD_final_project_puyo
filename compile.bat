@echo off
echo [1/2] Compiling Puyo Puyo Client (puyo.exe)...
g++ -std=c++11 -Wall -Wextra -static-libgcc -static-libstdc++ main.cpp Platform.cpp Network.cpp Character.cpp Player.cpp Enemy.cpp Account.cpp Board.cpp PuyoPair.cpp OnlineClient.cpp Game.cpp -lws2_32 -o puyo.exe
if %ERRORLEVEL% NEQ 0 goto :fail

echo [2/2] Compiling World Server (server.exe)...
g++ -std=c++11 -Wall -Wextra -static-libgcc -static-libstdc++ server.cpp Platform.cpp Network.cpp Account.cpp -lws2_32 -o server.exe
if %ERRORLEVEL% NEQ 0 goto :fail

echo Build succeeded! Generated puyo.exe and server.exe
goto :eof

:fail
echo Build failed! Please check the error messages above.
exit /b 1
