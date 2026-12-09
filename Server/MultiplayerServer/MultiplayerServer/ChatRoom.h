#pragma once
#include <WinSock2.h>
#include <string>
#include <unordered_set>


struct ChatRoom
{
	int ID = 0;
	std::string Name;
	// If there's a password, the room is private. Otherwise, it's public.
	std::string Password;

	SOCKET Owner = INVALID_SOCKET;

	std::unordered_set<SOCKET> Members;
};