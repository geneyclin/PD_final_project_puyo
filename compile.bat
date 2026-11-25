@echo off
echo [1/2] Configuring (first run downloads FTXUI)...
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
if %ERRORLEVEL% NEQ 0 goto :fail

echo [2/2] Building puyo.exe and server.exe...
cmake --build build -j
if %ERRORLEVEL% NEQ 0 goto :fail

echo Build succeeded! Generated puyo.exe and server.exe
goto :eof

:fail
echo Build failed! Please check the error messages above.
exit /b 1
