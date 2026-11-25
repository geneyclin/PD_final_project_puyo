cmake_minimum_required(VERSION 3.14)
project(PuyoPuyoESports LANGUAGES CXX)

# FTXUI 需要 C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# ---------------------------------------------------------
# FTXUI（選單與設定介面用的 Terminal UI 函式庫）
# 第一次編譯時會自動從 GitHub 下載指定版本
# ---------------------------------------------------------
include(FetchContent)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON)
set(FTXUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(FTXUI_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(FTXUI_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(FTXUI_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(ftxui
  GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI
  GIT_TAG        v6.1.9
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(ftxui)

if(MSVC)
  set(PUYO_WARNINGS /W3 /utf-8)
else()
  set(PUYO_WARNINGS -Wall -Wextra)
endif()

# 遊戲客戶端
add_executable(puyo
  main.cpp Platform.cpp Network.cpp Character.cpp Player.cpp Enemy.cpp
  Account.cpp Board.cpp PuyoPair.cpp OnlineClient.cpp Game.cpp MenuUI.cpp
)
target_compile_options(puyo PRIVATE ${PUYO_WARNINGS})
target_link_libraries(puyo PRIVATE ftxui::screen ftxui::dom ftxui::component)

# 世界紀錄暨媒合伺服器（不需要 FTXUI）
add_executable(server server.cpp Platform.cpp Network.cpp Account.cpp)
target_compile_options(server PRIVATE ${PUYO_WARNINGS})

if(WIN32)
  target_link_libraries(puyo   PRIVATE ws2_32)
  target_link_libraries(server PRIVATE ws2_32)
  if(MINGW)
    target_link_options(puyo   PRIVATE -static-libgcc -static-libstdc++)
    target_link_options(server PRIVATE -static-libgcc -static-libstdc++)
  endif()
endif()

# 讓執行檔輸出到專案根目錄，維持原本 ./puyo 與 ./server 的使用方式
set_target_properties(puyo server PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}
  RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_SOURCE_DIR}
  RUNTIME_OUTPUT_DIRECTORY_DEBUG ${CMAKE_SOURCE_DIR}
)
