#include "ChatServer.h"
#include "../../../Shared/Packet.h"
#include "../../../Shared/NetworkUtils.h"
#include <cstdio>

#pragma comment(lib, "ws2_32.lib")

ChatServer::ChatServer() : serverSocket(INVALID_SOCKET), isRunning(false), wsaInitialized(false) 
{
	FD_ZERO(&readFds);
}

ChatServer::~ChatServer() 
{
	Shutdown();
}

bool ChatServer::Init(int Port)
{
	WSADATA wsaData;
	if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
		printf("WSAStartup failed: %d\n", WSAGetLastError());
		return false;
	}

	wsaInitialized = true;

	serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

	if (serverSocket == INVALID_SOCKET) {
		printf("Socket creation failed: %d\n", WSAGetLastError());
		Shutdown();
		return false;
	}

	SOCKADDR_IN serverAddr = {};
	serverAddr.sin_family = AF_INET;
	serverAddr.sin_port = htons(Port);
	serverAddr.sin_addr.s_addr = htonl(INADDR_ANY);

	if (bind(serverSocket, (SOCKADDR*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
		printf("Bind failed: %d\n", WSAGetLastError());
		Shutdown();
		return false;
	}

	if (listen(serverSocket, SOMAXCONN) == SOCKET_ERROR) {
		printf("Listen failed: %d\n", WSAGetLastError());
		Shutdown();
		return false;
	}

	FD_ZERO(&readFds);
	FD_SET(serverSocket, &readFds);

	printf("Chat server initialized on port %d\n", Port);

	isRunning = true;
	return true;
}

void ChatServer::Shutdown()
{
	isRunning = false;
	for (const auto& entry : clients) {
		closesocket(entry.second.Socket);
	}

	clients.clear();
	FD_ZERO(&readFds);

	if (serverSocket != INVALID_SOCKET) {
		closesocket(serverSocket);
		serverSocket = INVALID_SOCKET;
	}

	if (wsaInitialized) {
		WSACleanup();
		wsaInitialized = false;
	}
}

void ChatServer::AcceptClient()
{
	SOCKADDR_IN clientAddr = {};
	int clientLen = sizeof(clientAddr);

	SOCKET clientSocket = accept(serverSocket, (SOCKADDR*)&clientAddr, &clientLen);

	if (clientSocket == INVALID_SOCKET)
	{
		printf("accept() failed: %d\n", WSAGetLastError());
		return;
	}

	if (readFds.fd_count >= FD_SETSIZE)
	{
		SendPacket(clientSocket, "FAIL", { "Server is full" });
		closesocket(clientSocket);
		return;
	}

	ClientSession session;
	session.Socket = clientSocket;
	session.Username = "User" + std::to_string(clientSocket);

	clients.emplace(clientSocket, session);
	FD_SET(clientSocket, &readFds);

	printf("New client accepted: [%llu]\n", clientSocket);

	SendWelcomeMessage(clientSocket);
	SendSessionInfo(clientSocket);
	SendNoticeMessage(clientSocket);
}

void ChatServer::DisconnectClient(SOCKET ClientSocket)
{
	std::string username = GetUsernameBySocket(ClientSocket);

	FD_CLR(ClientSocket, &readFds);
	clients.erase(ClientSocket);
	closesocket(ClientSocket);

	printf("Client disconnected: [%llu]\n", ClientSocket);

	BroadcastPacket("LEAVE", { std::to_string(ClientSocket), username });
}

void ChatServer::ReceiveData(SOCKET ClientSocket)
{
	char message[BUFFER_SIZE];

	int received = recv(ClientSocket, message, BUFFER_SIZE, 0);

	if (received <= 0)
	{
		DisconnectClient(ClientSocket);
		return;
	}

	std::string& buffer = clients.at(ClientSocket).ReceiveBuffer;

	buffer.append(message, received);

	std::string data;

	while (Packet::Extract(buffer, data))
	{
		if (data.size() + 2 > MAX_PACKET_SIZE || data.find(Packet::HEADER) != std::string::npos)
		{
			SendPacket(ClientSocket, "ERROR", { "Invalid packet format or size" });
			continue;
		}

		if (!ProcessPacket(ClientSocket, data))
		{
			DisconnectClient(ClientSocket);
			return;
		}
	}

	if (buffer.size() >= MAX_PACKET_SIZE)
	{
		buffer.clear();
		SendPacket(ClientSocket, "ERROR", { "Receive buffer limit exceeded" });
	}
}

void ChatServer::Run()
{
	while (isRunning)
	{
		fd_set tempFds = readFds;

		TIMEVAL timeout;
		timeout.tv_sec = 5;
		timeout.tv_usec = 0;

		int result = select(0, &tempFds, nullptr, nullptr, &timeout);

		if (result == SOCKET_ERROR)
		{
			printf("select() failed: %d\n", WSAGetLastError());
			break;
		}

		if (result == 0)
			continue;

		for (unsigned int i = 0; i < tempFds.fd_count; ++i)
		{
			SOCKET socket = tempFds.fd_array[i];

			if (socket == serverSocket)
				AcceptClient();
			else if (clients.find(socket) != clients.end())
				ReceiveData(socket);
		}
	}

	Shutdown();
}

// if false, the client should be disconnected.
bool ChatServer::ProcessPacket(SOCKET ClientSocket, const std::string& PacketData) {
	std::vector<std::string> fields = Packet::Parse(PacketData);

	if (fields.empty() || fields[0].empty()) {
		SendPacket(ClientSocket, "ERROR", { "Invalid packet format" });
		return true;
	}

	const std::string& type = fields[0];

	if (type == "CHAT") {
		if (fields.size() != 2 || !Packet::IsValidMessage(fields[1])) {
			SendPacket(ClientSocket, "ERROR", { "Invalid CHAT packet format" });
			return true;
		}

		BroadcastPacket("CHAT", { std::to_string(ClientSocket), GetUsernameBySocket(ClientSocket), fields[1] });

		SendPacket(ClientSocket, "SUCCESS", { "Message broadcast" });
	}
	else if (type == "WHISPER")
	{
		if (fields.size() != 3 || fields[1].empty() || !Packet::IsValidMessage(fields[2]))
		{
			SendPacket(ClientSocket, "ERROR", { "Invalid WHISPER packet format" });
			return true;
		}

		WhisperToOne(ClientSocket, fields[1], fields[2]);
	}
	else if (type == "LIST")
	{
		if (fields.size() != 1)
		{
			SendPacket(ClientSocket, "ERROR", { "Invalid LIST packet format" });
			return true;
		}

		SendUserList(ClientSocket);
	}
	else if (type == "HELP")
	{
		if (fields.size() != 1)
		{
			SendPacket(ClientSocket, "ERROR", { "Invalid HELP packet format" });
			return true;
		}

		SendHelpMenu(ClientSocket);
	}
	else if (type == "NICK")
	{
		if (fields.size() != 2)
		{
			SendPacket(ClientSocket, "ERROR", { "Invalid NICK packet format" });
			return true;
		}
		ChangeUsername(ClientSocket, fields[1]);
	}
	else if (type == "QUIT")
	{
		if (fields.size() != 1)
		{
			SendPacket(ClientSocket, "ERROR", { "Invalid QUIT packet format" });
			return true;
		}

		SendPacket(ClientSocket, "QUIT");
		return false;
	}
<<<<<<< Updated upstream
=======
	else if (type == "CREATE" || type == "JOIN")
	{
		if (fields.size() != 3 || fields[1].empty())
		{
			SendPacket(ClientSocket, "ERROR", { "Invalid " + type + " packet format" });
			return true;
		}
		if (type == "CREATE")
		{
			CreateRoom(ClientSocket, fields[1], fields[2]);
		}
		else
		{
			JoinRoom(ClientSocket, fields[1], fields[2]);
		}
	}
	else if (type == "ROOMS" || type == "ROOM" || type == "LEAVE")
	{
		if (fields.size() != 1)
		{
			SendPacket(ClientSocket, "ERROR", { "Invalid " + type + " packet format" });
			return true;
		}
		else if (type == "ROOMS" && fields.size() >= 4 && (fields.size() - 1) % 3 == 0)
		{
			printf("\n--- Available Rooms ---\n");

			for (size_t i = 1; i + 2 < fields.size(); i += 3)
			{
				printf("%s (%s users) [%s]\n", fields[i].c_str(), fields[i + 1].c_str(), fields[i + 2].c_str());
			}

			printf("-----------------------\n");
		}
		else if (type == "ROOM")
		{
			SendRoomInfo(ClientSocket);
		}
		else if (type == "LEAVE")
		{
			LeaveRoom(ClientSocket);
		}
	}
	else if (type == "KICK" || type == "TRANSFER")
	{
		if (fields.size() != 2 || fields[1].empty())
		{
			SendPacket(ClientSocket, "ERROR", { "Invalid " + type + " packet format" });
			return true;
		}

		if (type == "KICK")
			KickMember(ClientSocket, fields[1]);
		else
			TransferOwnership(ClientSocket, fields[1]);
	}
	else if (type == "PASSWORD")
	{
		if (fields.size() != 2)
		{
			SendPacket(ClientSocket, "ERROR", { "Invalid PASSWORD packet format" });
			return true;
		}

		ChangeRoomPassword(ClientSocket, fields[1]);
	}
>>>>>>> Stashed changes
	else {
		SendPacket(ClientSocket, "ERROR", { "Unknown packet type: " + type });
		return true;
	}
	return true;
}

bool ChatServer::SendPacket(SOCKET ClientSocket, const std::string& Type, const std::vector<std::string>& Args)
{
	return Network::SendAll(ClientSocket, Packet::Create(Type, Args));
}

void ChatServer::BroadcastPacket(const std::string& Type, const std::vector<std::string>& Args, SOCKET ExcludeSocket)
{
	for (const auto& entry : clients)
	{
		if (entry.first != ExcludeSocket)
			SendPacket(entry.first, Type, Args);
	}
}

void ChatServer::SendWelcomeMessage(SOCKET ClientSocket)
{
	SendPacket(ClientSocket, "WELCOME", { std::to_string(ClientSocket), GetUsernameBySocket(ClientSocket) });
}

void ChatServer::SendSessionInfo(SOCKET ClientSocket)
{
	for (const auto& entry : clients)
	{
		if (entry.first != ClientSocket)
			SendPacket(ClientSocket, "INFO", { std::to_string(entry.first), entry.second.Username });
	}
}

void ChatServer::SendNoticeMessage(SOCKET ClientSocket)
{
	BroadcastPacket("JOIN", { std::to_string(ClientSocket), GetUsernameBySocket(ClientSocket) }, ClientSocket);
}

void ChatServer::SendUserList(SOCKET ClientSocket)
{
	std::vector<std::string> users;

	for (const auto& entry : clients)
	{
		users.push_back(std::to_string(entry.first));
		users.push_back(entry.second.Username);
	}

	SendPacket(ClientSocket, "LIST", users);
}

void ChatServer::WhisperToOne(SOCKET ClientSocket, const std::string& TargetID, const std::string& Message)
{
	for (const auto& entry : clients)
	{
		if (std::to_string(entry.first) != TargetID && entry.second.Username != TargetID)
			continue;

		if (SendPacket(entry.first, "WHISPER", { std::to_string(ClientSocket), GetUsernameBySocket(ClientSocket), Message }))
			SendPacket(ClientSocket, "SUCCESS", { "Whisper sent to " + entry.second.Username });
		else
			SendPacket(ClientSocket, "FAIL", { "Failed to deliver whisper" });

		return;
	}

	SendPacket(ClientSocket, "FAIL", { "Target user not found" });
}

void ChatServer::SendHelpMenu(SOCKET ClientSocket)
{
	SendPacket(ClientSocket, "HELP", {
		"Available commands:",
		"/w <ID or Username> <Message> - Send a private message",
		"/whisper - Alias for /w",
		"/list - List connected users",
		"/l - Alias for /list",
		"/quit - Disconnect from server",
		"/q - Alias for /quit",
		"/help - Display help menu",
		"/h - Alias for /help",
<<<<<<< Updated upstream
		"Type normally to broadcast a message."
=======
		"/create <RoomName> [Password] - Create and enter a room",
		"/join <RoomName> [Password] - Join an existing room",
		"/rooms - List available rooms",
		"/room - Display current room information",
		"/leave - Return to the lobby",
		"/nick <Username> - Change username",
		"/kick <Username> - Kick a room member (owner only)",
		"/transfer <Username> - Transfer room ownership (owner only)",
		"/password [Password] - Change or remove password (owner only)",
		"Type normally to broadcast a message to your current room."
>>>>>>> Stashed changes
		});
}

bool ChatServer::IsUsernameValid(const std::string& Username)
{
	if (Username.size() < 3 || Username.size() > 20)
		return false;

	for (char c : Username)
	{
		bool isLetter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
		bool isNumber = c >= '0' && c <= '9';

		if (!isLetter && !isNumber && c != '_')
			return false;
	}

	// Prevent ambiguity between usernames and session IDs.
	return (Username[0] >= 'a' && Username[0] <= 'z') ||
		(Username[0] >= 'A' && Username[0] <= 'Z');
}

bool ChatServer::IsUsernameTaken(const std::string& Username)
{
	for (const auto& entry : clients)
	{
		if (entry.second.Username == Username)
			return true;
	}

	return false;
}

std::string ChatServer::GetUsernameBySocket(SOCKET ClientSocket)
{
	auto it = clients.find(ClientSocket);

	if (it != clients.end())
		return it->second.Username;

	return "Unknown";
}

void ChatServer::ChangeUsername(SOCKET ClientSocket, const std::string& Username)
{
	if (!IsUsernameValid(Username))
	{
		SendPacket(ClientSocket, "FAIL", { "Username must contain 3-20 alphanumeric or underscore characters and start with a letter" });
		return;
	}

	std::string oldUsername = GetUsernameBySocket(ClientSocket);

	if (oldUsername == Username)
	{
		SendPacket(ClientSocket, "SUCCESS", { "Username unchanged" });
		return;
	}

	if (IsUsernameTaken(Username))
	{
		SendPacket(ClientSocket, "FAIL", { "Username is already taken" });
		return;
	}

	clients.at(ClientSocket).Username = Username;

	SendPacket(ClientSocket, "SUCCESS", { "Username changed to " + Username });
	BroadcastPacket("NICK", { std::to_string(ClientSocket), oldUsername, Username });
<<<<<<< Updated upstream
}
=======
}

void ChatServer::BroadcastToRoom(const std::string& RoomName, const std::string& Type, const std::vector<std::string>& Args, SOCKET ExcludeSocket)
{
	auto it = rooms.find(RoomName);
	if (it == rooms.end())
		return;
	for (SOCKET memberSocket : it->second.Members)
	{
		if (memberSocket != ExcludeSocket)
			SendPacket(memberSocket, Type, Args);
	}
}

bool ChatServer::IsRoomNameValid(const std::string& RoomName)
{
	if (RoomName.size() < 3 || RoomName.size() > 20)
		return false;
	for (char c : RoomName)
	{
		bool isLetter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
		bool isNumber = c >= '0' && c <= '9';
		if (!isLetter && !isNumber && c != '_')
			return false;
	}
	return true;
}

void ChatServer::CreateRoom(SOCKET ClientSocket, const std::string& RoomName, const std::string& Password)
{
	if (!IsRoomNameValid(RoomName))
	{
		SendPacket(ClientSocket, "FAIL", { "Room name must contain 3-20 alphanumeric or underscore characters" });
		return;
	}

	if (rooms.find(RoomName) != rooms.end())
	{
		SendPacket(ClientSocket, "FAIL", { "Room name is already taken" });
		return;
	}

	ChatRoom room;
	room.Name = RoomName;
	room.Password = Password;
	room.Owner = ClientSocket;

	rooms.emplace(RoomName, room);

	JoinRoom(ClientSocket, RoomName, Password);
}

void ChatServer::RemoveFromRoom(SOCKET ClientSocket)
{
	std::string roomName = clients.at(ClientSocket).RoomName;
	auto it = rooms.find(roomName);

	if (it == rooms.end())
		return;

	it->second.Members.erase(ClientSocket);

	BroadcastToRoom(roomName, "ROOM_LEAVE", { std::to_string(ClientSocket), GetUsernameBySocket(ClientSocket) }, ClientSocket);

	// Delete empty rooms except for the default "Lobby"
	if (it->second.Members.empty() && roomName != "Lobby")
	{
		rooms.erase(it);
		printf("Empty room deleted: %s\n", roomName.c_str());
	}
	else if (roomName != "Lobby" && it->second.Owner == ClientSocket)
	{
		// If the owner leaves, assign a new owner (the first member in the set)
		it->second.Owner = *it->second.Members.begin();

		BroadcastToRoom(roomName, "ROOM_OWNER", { GetUsernameBySocket(it->second.Owner) });
	}
}

void ChatServer::JoinRoom(SOCKET ClientSocket, const std::string& RoomName, const std::string& Password)
{
	// Check if the room exists
	auto it = rooms.find(RoomName);

	if (it == rooms.end())
	{
		// Doesnt exist... send error message
		SendPacket(ClientSocket, "FAIL", { "Room does not exist" });
		return;
	}

	ChatRoom* room = &it->second;
	room = &rooms.at(RoomName);
	if (rooms.find(RoomName) == rooms.end())
	{
		SendPacket(ClientSocket, "FAIL", { "Room does not exist" });
		return;
	}
	if (!room->Password.empty() && room->Password != Password)
	{
		SendPacket(ClientSocket, "FAIL", { "Incorrect password for room" });
		return;
	}
	ClientSession& session = clients.at(ClientSocket);
	if (session.RoomName == RoomName)
	{
		SendPacket(ClientSocket, "FAIL", { "You are already in this room" });
		return;
	}

	RemoveFromRoom(ClientSocket);

	session.RoomName = RoomName;
	rooms.at(RoomName).Members.insert(ClientSocket);

	SendPacket(ClientSocket, "SUCCESS", { "Joined room: " + RoomName});
	BroadcastToRoom(RoomName, "ROOM_JOIN", { std::to_string(ClientSocket), GetUsernameBySocket(ClientSocket) }, ClientSocket);

	SendRoomInfo(ClientSocket);
}

void ChatServer::LeaveRoom(SOCKET ClientSocket)
{
	if (clients.at(ClientSocket).RoomName == "Lobby")
	{
		SendPacket(ClientSocket, "FAIL", { "You are already in the Lobby" });
		return;
	}

	// Join the lobby room after leaving the current room
	JoinRoom(ClientSocket, "Lobby", "");
}

void ChatServer::SendRoomList(SOCKET ClientSocket)
{
	std::vector<std::string> roomNames;
	std::string passwordProtected;
	for (const auto& entry : rooms)
	{
		roomNames.push_back(entry.second.Name);
		roomNames.push_back(std::to_string(entry.second.Members.size()));
		roomNames.push_back(entry.second.Password.empty() ? "PUBLIC" : "PRIVATE");
	}

	SendPacket(ClientSocket, "ROOMS", roomNames);
}

void ChatServer::SendRoomInfo(SOCKET ClientSocket)
{
	const std::string& roomName = clients.at(ClientSocket).RoomName;
	const ChatRoom& room = rooms.at(roomName);

	std::vector<std::string> roomInfo = { roomName };
	for (SOCKET socket : room.Members)
	{
		std::string username = GetUsernameBySocket(socket);

		if (socket == room.Owner)
			username += " [OWNER]";

		roomInfo.push_back(username);
	}

	SendPacket(ClientSocket, "ROOM", roomInfo);
}

bool ChatServer::IsRoomOwner(SOCKET ClientSocket)
{
	const std::string& roomName = clients.at(ClientSocket).RoomName;

	if (roomName == "Lobby")
		return false;

	auto it = rooms.find(roomName);

	return it != rooms.end() && it->second.Owner == ClientSocket;
}

SOCKET ChatServer::FindRoomMember(const std::string& RoomName, const std::string& TargetUsername)
{
	auto it = rooms.find(RoomName);

	if (it == rooms.end())
		return INVALID_SOCKET;

	for (SOCKET memberSocket : it->second.Members)
	{
		if (GetUsernameBySocket(memberSocket) == TargetUsername)
			return memberSocket;
	}

	return INVALID_SOCKET;
}

void ChatServer::KickMember(SOCKET ClientSocket, const std::string& TargetUsername)
{
	if (!IsRoomOwner(ClientSocket))
	{
		SendPacket(ClientSocket, "FAIL", { "Only the room owner can kick members" });
		return;
	}

	std::string roomName = clients.at(ClientSocket).RoomName;
	SOCKET targetSocket = FindRoomMember(roomName, TargetUsername);

	if (targetSocket == INVALID_SOCKET || targetSocket == ClientSocket)
	{
		SendPacket(ClientSocket, "FAIL", { "Invalid kick target" });
		return;
	}

	SendPacket(targetSocket, "ROOM_KICK", { roomName });

	JoinRoom(targetSocket, "Lobby", "");

	SendPacket(ClientSocket, "SUCCESS", { TargetUsername + " has been kicked" });
}

void ChatServer::TransferOwnership(SOCKET ClientSocket, const std::string& TargetUsername)
{
	if (!IsRoomOwner(ClientSocket))
	{
		SendPacket(ClientSocket, "FAIL", { "Only the room owner can transfer ownership" });
		return;
	}

	std::string roomName = clients.at(ClientSocket).RoomName;
	SOCKET targetSocket = FindRoomMember(roomName, TargetUsername);

	if (targetSocket == INVALID_SOCKET || targetSocket == ClientSocket)
	{
		SendPacket(ClientSocket, "FAIL", { "Invalid ownership transfer target" });
		return;
	}

	rooms.at(roomName).Owner = targetSocket;

	SendPacket(ClientSocket, "SUCCESS", { "Ownership transferred to " + TargetUsername });

	BroadcastToRoom(roomName, "ROOM_OWNER", { TargetUsername });
}

void ChatServer::ChangeRoomPassword(SOCKET ClientSocket, const std::string& Password)
{
	if (!IsRoomOwner(ClientSocket))
	{
		SendPacket(ClientSocket, "FAIL", { "Only the room owner can change the password" });
		return;
	}

	if (!Password.empty() && !Packet::IsValidMessage(Password))
	{
		SendPacket(ClientSocket, "FAIL", { "Invalid password" });
		return;
	}

	std::string roomName = clients.at(ClientSocket).RoomName;
	ChatRoom& room = rooms.at(roomName);

	room.Password = Password;

	SendPacket(ClientSocket, "SUCCESS", { "Room password updated" });

	BroadcastToRoom(roomName, "ROOM_PRIVACY", { roomName, Password.empty() ? "PUBLIC" : "PRIVATE" });
}

>>>>>>> Stashed changes
