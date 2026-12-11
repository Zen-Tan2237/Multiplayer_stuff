#pragma once

#include <WinSock2.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "ClientSession.h"
#include "ChatRoom.h"

class ChatServer {

public: 
	ChatServer();
	~ChatServer();

	bool Init(int port);
	void Run();
	void Shutdown();

private:
	static constexpr size_t BUFFER_SIZE = 1024;
	static constexpr size_t MAX_PACKET_SIZE = 4096;

	SOCKET serverSocket;
	fd_set readFds;

	bool isRunning;
	bool wsaInitialized;
	std::unordered_map<SOCKET, ClientSession> clients;

	// Connection management
	void AcceptClient();
	void DisconnectClient(SOCKET ClientSocket);
	void ReceiveData(SOCKET ClientSocket);

	// Packet handling
	bool SendPacket(SOCKET ClientSocket, const std::string& Type, const std::vector<std::string>& Args = {});
	void BroadcastPacket(const std::string& Type, const std::vector<std::string>& Args = {}, SOCKET ExcludeSocket = INVALID_SOCKET);
	bool ProcessPacket(SOCKET ClientSocket, const std::string& PacketData);

	// Chat features
	void SendWelcomeMessage(SOCKET ClientSocket);
	void SendSessionInfo(SOCKET ClientSocket);
	void SendNoticeMessage(SOCKET ClientSocket);
	void WhisperToOne(SOCKET ClientSocket, const std::string& TargetUsername, const std::string& Message);
	void SendUserList(SOCKET ClientSocket);
	void SendHelpMenu(SOCKET ClientSocket);

	//Username management
	void ChangeUsername(SOCKET ClientSocket, const std::string& NewUsername);
	bool IsUsernameValid(const std::string& Username);
	bool IsUsernameTaken(const std::string& Username);
	std::string GetUsernameBySocket(SOCKET ClientSocket);

	// Chatroom management
	std::unordered_map<std::string, ChatRoom> rooms;

	void CreateRoom(SOCKET ClientSocket, const std::string& RoomName, const std::string& Password);
	void JoinRoom(SOCKET ClientSocket, const std::string& RoomName, const std::string& Password);
	void LeaveRoom(SOCKET ClientSocket);
	void RemoveFromRoom(SOCKET ClientSocket);
	void SendRoomList(SOCKET ClientSocket);
	void SendRoomInfo(SOCKET ClientSocket);
	
	bool IsRoomNameValid(const std::string& RoomName);

	void BroadcastToRoom(const std::string& RoomName, const std::string& Type, const std::vector<std::string>& Args = {}, SOCKET ExcludeSocket = INVALID_SOCKET);

	// Chatroom admin management
	bool IsRoomOwner(SOCKET ClientSocket);
	SOCKET FindRoomMember(const std::string& RoomName, const std::string& TargetUsername);
	
	void KickMember(SOCKET ClientSocket, const std::string& TargetUsername);
	void TransferOwnership(SOCKET ClientSocket, const std::string& TargetUsername);
	void ChangeRoomPassword(SOCKET ClientSocket, const std::string& NewPassword);

	// Friend management
	SOCKET FindClientByUsername(const std::string& Username);
	void SendFriendRequest(SOCKET ClientSocket, const std::string& Username);
	void AcceptFriendRequest(SOCKET ClientSocket, const std::string& Username);
	void DeclineFriendRequest(SOCKET ClientSocket, const std::string& Username);
	void RemoveFriend(SOCKET ClientSocket, const std::string& Username);

	void SendFriendsList(SOCKET ClientSocket);
	void SendFriendRequestList(SOCKET ClientSocket);
	void CleanupFriends(SOCKET ClientSocket);

};