# 透過 CMake 建置（會自動下載 FTXUI），產出 ./puyo 與 ./server
BUILD_DIR = build

all:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release
	cmake --build $(BUILD_DIR) -j

puyo server: all

clean:
	rm -rf $(BUILD_DIR)
	rm -f puyo server puyo.exe server.exe

.PHONY: all clean puyo server
