#pragma once

#include <WinSock2.h>
#include <string>
#include <unordered_set>

struct ClientSession {
	SOCKET Socket = INVALID_SOCKET;
	std::string ReceiveBuffer;
	std::string Username;
	std::string RoomName = "Lobby";

	int roomID = 0;

	std::unordered_set<SOCKET> Friends;
	std::unordered_set<SOCKET> FriendRequests;
};
