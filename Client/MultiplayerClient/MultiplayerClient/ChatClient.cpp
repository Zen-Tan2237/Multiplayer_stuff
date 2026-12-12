#include "ChatClient.h"
#include "../../../Shared/Packet.h"
#include "../../../Shared/NetworkUtils.h"

#include <cstdio>
#include <conio.h>
#include <ws2tcpip.h>
#include <sstream>

#pragma comment(lib, "Ws2_32.lib")

ChatClient::ChatClient()
	: connectSocket(INVALID_SOCKET), isRunning(false), wsaInitialised(false)
{
	FD_ZERO(&readFds);
}

ChatClient::~ChatClient()
{
	Shutdown();
}

bool ChatClient::Init(const std::string& IPAddress, int Port)
{
	WSADATA wsaData;

	if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
	{
		printf("WSAStartup() failed.\n");
		return false;
	}

	wsaInitialised = true;

	connectSocket = socket(AF_INET, SOCK_STREAM, 0);

	if (connectSocket == INVALID_SOCKET)
	{
		printf("socket() failed: %d\n", WSAGetLastError());
		Shutdown();
		return false;
	}

	SOCKADDR_IN serverAddr = {};
	serverAddr.sin_family = AF_INET;
	serverAddr.sin_port = htons(Port);

	if (inet_pton(AF_INET, IPAddress.c_str(), &serverAddr.sin_addr) != 1)
	{
		printf("Invalid IP address.\n");
		Shutdown();
		return false;
	}

	if (connect(connectSocket, (SOCKADDR*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR)
	{
		printf("Connection failed: %d\n", WSAGetLastError());
		Shutdown();
		return false;
	}

	FD_ZERO(&readFds);
	FD_SET(connectSocket, &readFds);

	isRunning = true;

	printf("Connected to %s:%d\n", IPAddress.c_str(), Port);

	return true;
}

void ChatClient::Shutdown()
{
	isRunning = false;

	inputBuffer.clear();
	receiveBuffer.clear();

	FD_ZERO(&readFds);

	if (connectSocket != INVALID_SOCKET)
	{
		closesocket(connectSocket);
		connectSocket = INVALID_SOCKET;
	}

	if (wsaInitialised)
	{
		WSACleanup();
		wsaInitialised = false;
	}
}

// just a container for legacy code. Not refactoring cus it works.
bool ChatClient::SendPacket(const std::string& Type, const std::vector<std::string>& Args)
{
	return Network::SendAll(connectSocket, Packet::Create(Type, Args));
}

bool ChatClient::HandleKeyboard()
{
	if (!_kbhit())
		return true;

	int key = _getch();

	if (key == '\r' || key == '\n')
	{
		printf("\n");

		bool success = ProcessInput(inputBuffer);
		inputBuffer.clear();

		if (!success)
		{
			printf("Failed to send message.\n");
			return false;
		}

		PrintPrompt();
	}
	else if (key == '\b')
	{
		if (!inputBuffer.empty())
		{
			inputBuffer.pop_back();
			printf("\b \b");
		}
	}
	else if (key == 0 || key == 224)
	{
		_getch();
	}
	else if (key >= 32 && key <= 126)
	{
		if (inputBuffer.size() < Packet::MAX_MESSAGE_LENGTH)
		{
			inputBuffer += static_cast<char>(key);
			putchar(key);
		}
	}

	return true;
}

void ChatClient::PrintPrompt()
{
	printf("Enter message: %s", inputBuffer.c_str());
	fflush(stdout);
}

bool ChatClient::ReceiveData()
{
	char message[BUFFER_SIZE];

	int received = recv(connectSocket, message, BUFFER_SIZE, 0);

	if (received == SOCKET_ERROR)
	{
		printf("\nrecv() failed: %d\n", WSAGetLastError());
		return false;
	}

	if (received == 0)
	{
		printf("\nDisconnected from server.\n");
		return false;
	}

	receiveBuffer.append(message, received);

	std::string data;

	ClearPrompt();

	while (Packet::Extract(receiveBuffer, data))
	{
		if (data.size() + 2 > MAX_PACKET_SIZE || data.find(Packet::HEADER) != std::string::npos)
		{
			printf("[ERROR] Invalid packet.\n");
			continue;
		}

		ProcessPacket(data);

		if (!isRunning)
			return false;
	}

	if (receiveBuffer.size() >= MAX_PACKET_SIZE)
	{
		receiveBuffer.clear();
		printf("[ERROR] Receive buffer limit exceeded.\n");
	}

	PrintPrompt();

	return true;
}

bool ChatClient::ProcessInput(const std::string& Input)
{
	if (Input.empty())
		return true;

	// Normal chat message.
	if (Input[0] != '/')
	{
		if (!Packet::IsValidMessage(Input))
		{
			printf("[ERROR] Invalid message. Ensure it is not empty, does not exceed %zu characters, and contains valid characters.\n", Packet::MAX_MESSAGE_LENGTH);
			return true;
		}

		return SendPacket("CHAT", { Input });
	}

	std::istringstream stream(Input);

	std::string command;
	stream >> command;

	if (command == "/list" || command == "/l" ||
		command == "/help" || command == "/h" ||
		command == "/quit" || command == "/q" ||
		command == "/rooms" || command == "/room" || command == "/leave")
	{
		std::string extra;

		if (stream >> extra)
		{
			printf("[ERROR] Unexpected command arguments.\n");
			return true;
		}
	}

	if (command == "/w" || command == "/whisper")
	{

		std::string targetID;
		std::string message;

		stream >> targetID;

		std::getline(stream >> std::ws, message);
		
		if (targetID.empty() || !Packet::IsValidMessage(message))
		{
			printf("[ERROR] Usage: /w <ID> <Message>\n");
			return true;
		}

		return SendPacket("WHISPER", { targetID, message });
	}
	else if (command == "/list" || command == "/l")
	{
		return SendPacket("LIST");
	}
	else if (command == "/quit" || command == "/q")
	{
		return SendPacket("QUIT");
	}
	else if (command == "/help" || command == "/h")
	{
		return SendPacket("HELP");
	}
	else if (command == "/nick")
	{
		std::string username;
		std::string extra;

		if (!(stream >> username) || (stream >> extra))
		{
			printf("[ERROR] Usage: /nick <Username>\n");
			return true;
		}

		return SendPacket("NICK", { username });
	}
	else if (command == "/create" || command == "/join")
	{
		std::string roomName;
		// should allow password to be empty...
		std::string password;
		std::string extra;

		stream >> roomName;
		stream >> password;
		stream >> extra;

		if (roomName.empty() || !extra.empty())
		{
			printf("[ERROR] Usage: %s <RoomName> [Password]\n", command.c_str());
			return true;
		}

		return SendPacket(command == "/create" ? "CREATE" : "JOIN", { roomName, password });
	}
	else if (command == "/rooms") {
		return SendPacket("ROOMS");
	}
	else if (command == "/room") {
		return SendPacket("ROOM");
	}
	else if (command == "/leave") {
		return SendPacket("LEAVE");
	}
	else if (command == "/kick" || command == "/transfer")
	{
		std::string username;
		std::string extra;

		if (!(stream >> username) || (stream >> extra))
		{
			printf("[ERROR] Usage: %s <Username>\n", command.c_str());
			return true;
		}

		return SendPacket(command == "/kick" ? "KICK" : "TRANSFER", { username });
	}
	else if (command == "/password")
	{
		std::string password;
		std::string extra;

		stream >> password;

		if (stream >> extra)
		{
			printf("[ERROR] Usage: /password [Password]\n");
			return true;
		}

		return SendPacket("PASSWORD", { password });
	}
	else if (command == "/friend" || command == "/accept" ||
		command == "/decline" || command == "/unfriend")
	{
		std::string username;
		std::string extra;

		if (!(stream >> username) || (stream >> extra))
		{
			printf("[ERROR] Usage: %s <Username>\n", command.c_str());
			return true;
		}

		if (command == "/friend")
			return SendPacket("FRIEND", { username });
		else if (command == "/accept")
			return SendPacket("ACCEPT", { username });
		else if (command == "/decline")
			return SendPacket("DECLINE", { username });
		else
			return SendPacket("UNFRIEND", { username });
	}
	else if (command == "/friends" || command == "/requests")
	{
		std::string extra;

		if (stream >> extra)
		{
			printf("[ERROR] Unexpected command arguments.\n");
			return true;
		}

		return SendPacket(command == "/friends" ? "FRIENDS" : "REQUESTS");
	}
	else
	{
		printf("[ERROR] Unknown command.\n");
	}

	return true;
}

void ChatClient::ProcessPacket(const std::string& PacketData)
{
	auto fields = Packet::Parse(PacketData);

	if (fields.empty())
		return;

	const std::string& type = fields[0];

	if (type == "WELCOME" && fields.size() == 3)
	{
		printf("Welcome, %s! Your ID is %s\n", fields[2].c_str(), fields[1].c_str());
	}
	else if (type == "INFO" && fields.size() == 3)
	{
		printf("%s [%s] is already connected.\n", fields[2].c_str(), fields[1].c_str());
	}
	else if (type == "JOIN" && fields.size() == 3)
	{
		printf("%s [%s] has joined.\n", fields[2].c_str(), fields[1].c_str());
	}
	else if (type == "LEAVE" && fields.size() == 3)
	{
		printf("%s [%s] has disconnected.\n", fields[2].c_str(), fields[1].c_str());
	}
	else if (type == "CHAT" && fields.size() == 4)
	{
		printf("[%s]: %s\n", fields[2].c_str(), fields[3].c_str());
	}
	else if ((type == "SUCCESS" || type == "FAIL" || type == "ERROR") && fields.size() == 2)
	{
		printf("[%s] %s\n", type.c_str(), fields[1].c_str());
	}
	else if (type == "WHISPER" && fields.size() == 4)
	{
		printf("[WHISPER from %s]: %s\n", fields[2].c_str(), fields[3].c_str());
	}
	else if (type == "LIST" && fields.size() >= 3 && fields.size() % 2 == 1)
	{
		printf("\n--- Connected Users (%zu) ---\n", (fields.size() - 1) / 2);

		for (size_t i = 1; i + 1 < fields.size(); i += 2)
		{
			printf("[%s] %s\n", fields[i].c_str(), fields[i + 1].c_str());
		}

		printf("---------------------------\n");
	}
	else if (type == "NICK" && fields.size() == 4)
	{
		printf("%s is now known as %s.\n", fields[2].c_str(), fields[3].c_str());
	}
	else if (type == "HELP" && fields.size() >= 2)
	{
		printf("\n========== HELP ==========\n");

		for (size_t i = 1; i < fields.size(); ++i)
		{
			printf("%s\n", fields[i].c_str());
		}

		printf("==========================\n");
	}
	else if (type == "QUIT" && fields.size() == 1)
	{
		printf("Successfully disconnected. Goodbye!\n");
		isRunning = false;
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
	else if (type == "ROOM" && fields.size() >= 3)
	{
		printf("\n--- Room: %s ---\n", fields[1].c_str());
		printf("Members (%zu):\n", fields.size() - 2);

		for (size_t i = 2; i < fields.size(); ++i)
		{
			printf(" - %s\n", fields[i].c_str());
		}

		printf("-----------------------\n");
	}
	else if (type == "ROOM_JOIN" && fields.size() == 3)
	{
		printf("%s has joined room %s.\n", fields[1].c_str(), fields[2].c_str());
	}
	else if (type == "ROOM_LEAVE" && fields.size() == 3)
	{
		printf("%s has left room %s.\n", fields[1].c_str(), fields[2].c_str());
	}
	else if (type == "ROOM_OWNER" && fields.size() == 2)
	{
		printf("%s is now the room owner.\n", fields[1].c_str());
	}
	else if (type == "ROOM_KICK" && fields.size() == 2)
	{
		printf("You have been kicked from room %s.\n", fields[1].c_str());
	}
	else if (type == "ROOM_PRIVACY" && fields.size() == 3)
	{
		printf("Room %s is now %s.\n", fields[1].c_str(), fields[2].c_str());
	}
	else if (type == "FRIEND_REQUEST" && fields.size() == 2)
	{
		printf("%s has sent you a friend request.\n", fields[1].c_str());
		printf("Use /accept %s or /decline %s\n", fields[1].c_str(), fields[1].c_str());
	}
	else if (type == "FRIEND_ACCEPT" && fields.size() == 2)
	{
		printf("%s has accepted your friend request.\n", fields[1].c_str());
	}
	else if (type == "FRIEND_DECLINE" && fields.size() == 2)
	{
		printf("%s has declined your friend request.\n", fields[1].c_str());
	}
	else if (type == "FRIEND_REMOVE" && fields.size() == 2)
	{
		printf("%s has removed you from their friends list.\n", fields[1].c_str());
	}
	else if (type == "FRIEND_OFFLINE" && fields.size() == 2)
	{
		printf("Friend %s disconnected and was removed from your friends list.\n", fields[1].c_str());
	}
	else if (type == "FRIEND_CANCEL" && fields.size() == 2)
	{
		printf("Friend request from %s cancelled due to disconnection.\n", fields[1].c_str());
	}
	else if (type == "FRIENDS" || type == "REQUESTS")
	{
		printf("\n--- %s (%zu) ---\n", type == "FRIENDS" ? "Friends List" : "Pending Friend Requests", fields.size() - 1);

		if (fields.size() == 1)
			printf("None.\n");

		for (size_t i = 1; i < fields.size(); ++i)
		{
			printf(" - %s\n", fields[i].c_str());
		}

		printf("-----------------------\n");
	}
	else
	{
		printf("[ERROR] Invalid or unknown server packet.\n");
	}
}

void ChatClient::Run()
{
	PrintPrompt();

	while (isRunning)
	{
		if (!HandleKeyboard())
			break;

		fd_set tempFds = readFds;

		TIMEVAL timeout;
		timeout.tv_sec = 0;
		timeout.tv_usec = 1000;

		int result = select(0, &tempFds, nullptr, nullptr, &timeout);

		if (result == SOCKET_ERROR)
		{
			printf("\nselect() failed: %d\n", WSAGetLastError());
			break;
		}

		if (result > 0 && !ReceiveData())
			break;
	}

	Shutdown();
}

void ChatClient::ClearPrompt()
{
	size_t promptLength = strlen("Enter message: ") + inputBuffer.size();
	printf("\r%*s\r", static_cast<int>(promptLength), "");
	fflush(stdout);
}