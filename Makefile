CXX         = g++
CXXFLAGS    = -std=c++11 -Wall -Wextra -O2
CLIENT_SRCS = main.cpp Platform.cpp Network.cpp Character.cpp Player.cpp Enemy.cpp Account.cpp Board.cpp PuyoPair.cpp OnlineClient.cpp Game.cpp
SERVER_SRCS = server.cpp Platform.cpp Network.cpp Account.cpp

all: puyo server

puyo: $(CLIENT_SRCS)
	$(CXX) $(CXXFLAGS) $(CLIENT_SRCS) -o puyo

server: $(SERVER_SRCS)
	$(CXX) $(CXXFLAGS) $(SERVER_SRCS) -o server

clean:
	rm -f puyo server puyo.exe server.exe
