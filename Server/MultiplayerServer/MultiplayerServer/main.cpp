//#include <string>
//#include <vector>
//#include <unordered_map>
//#include "../../../Shared/Packet.h"
//#include "../../../Shared/NetworkUtils.h"
//#include <stdio.h>
//#include <string.h>
//#include <winsock2.h>
///// Link with ws2_32.lib
//#pragma comment(lib, "Ws2_32.lib")
//#define BUFSIZE 1024
//#define PORT_NUMBER 7890
//
//std::unordered_map<SOCKET, std::string> RecieveBuffers; // Buffer for each socket to store incomplete packets
//constexpr size_t MAX_PACKET_SIZE = 4096; // Define a maximum packet size to prevent buffer overflow
//
//
//bool SendPacket(SOCKET ClientSocket, const std::string& Type, const std::vector<std::string>& Args = {}) {
//	return Network::SendAll(ClientSocket, Packet::Create(Type, Args));
//}
//
//void BroadcastPacket(const fd_set& ReadFds, const std::string& Type, const std::vector<std::string>& Args = {}, SOCKET ExcludeSocket = INVALID_SOCKET) {
//	for (unsigned int i = 1; i < ReadFds.fd_count; ++i) {
//		SOCKET target = ReadFds.fd_array[i];
//
//		if (target != ExcludeSocket) {
//			SendPacket(target, Type, Args);
//		}
//	}
//}
//
//void send_welcome_message(SOCKET ClientSocket)
//{
//	SendPacket(ClientSocket, "WELCOME", { std::to_string(ClientSocket) });
//}
//
//void session_info_message(fd_set ReadFds, SOCKET ClientSocket)
//{ // ClientSocket is socket descriptor for new incomer.
//	for (unsigned int i = 1; i < ReadFds.fd_count; ++i)
//	{
//		SOCKET target = ReadFds.fd_array[i];
//		if (target != ClientSocket) {
//			SendPacket(ClientSocket, "INFO", { std::to_string(target) });
//		}
//	}
//}
//void send_notice_message(fd_set ReadFds, SOCKET ClientSocket)
//// send info of new incomer to previous connected clients.
//{
//	BroadcastPacket(ReadFds, "JOIN", { std::to_string(ClientSocket) }, ClientSocket);
//}
//
//void WhisperToOne(const fd_set& ReadFds, SOCKET ClientSocket, const std::string& TargetID, const std::string& Message) {
//	for (unsigned int i = 1; i < ReadFds.fd_count; ++i) {
//		SOCKET target = ReadFds.fd_array[i];
//
//		if (std::to_string(target) != TargetID) {
//			continue; // Skip if this is not the target client
//		}
//
//		if(SendPacket(target, "WHISPER", { std::to_string(ClientSocket), Message })) {
//			SendPacket(ClientSocket, "SUCCESS", { "Whisper sent to " + TargetID });
//		} 
//		else {
//			SendPacket(ClientSocket, "ERROR", { "Failed to send whisper to " + TargetID });
//		}
//
//		return; // Exit after sending to the target client
//	}
//}
//
//void SendUserList(const fd_set& ReadFds, SOCKET ClientSocket) {
//	std::vector<std::string> Users;
//
//	for (unsigned int i = 1; i < ReadFds.fd_count; ++i)
//	{
//		Users.push_back(std::to_string(ReadFds.fd_array[i]));
//	}
//
//	SendPacket(ClientSocket, "LIST", Users);
//}
//
//void DisconnectClient(fd_set& ReadFds, SOCKET ClientSocket) {
//	FD_CLR(ClientSocket, &ReadFds);
//	RecieveBuffers.erase(ClientSocket); // Remove buffer for the disconnected client
//	closesocket(ClientSocket);
//
//	printf("Client disconnected: Socket Handle [%llu]\n", ClientSocket);
//
//	BroadcastPacket(ReadFds, "LEAVE", { std::to_string(ClientSocket) });
//}
//
//void SendHelpMenu(SOCKET ClientSocket)
//{
//	SendPacket(ClientSocket, "HELP", {
//		"Available commands:",
//		"/w <ID> <Message> - Send a private message",
//		"/whisper - Alias for /w",
//		"/list - List connected users",
//		"/l - Alias for /list",
//		"/quit - Disconnect from server",
//		"/q - Alias for /quit",
//		"/help - Display help menu",
//		"/h - Alias for /help",
//		"Type normally to broadcast a message."
//		});
//}
//
//// if false, the client should be disconnected.
//bool ProcessPacket(const fd_set& ReadFds, SOCKET ClientSocket, const std::string& PacketData) {
//	std::vector<std::string> fields = Packet::Parse(PacketData);
//
//	if (fields.empty() || fields[0].empty()) {
//		SendPacket(ClientSocket, "ERROR", { "Invalid packet format" });
//		return true;
//	}
//
//	const std::string& type = fields[0];
//
//	if (type == "CHAT") {
//		if (fields.size() != 2 || !Packet::IsValidMessage(fields[1])) {
//			SendPacket(ClientSocket, "ERROR", { "Invalid CHAT packet format" });
//			return true;
//		}
//
//		BroadcastPacket(ReadFds, "CHAT", { std::to_string(ClientSocket), fields[1] });
//
//		SendPacket(ClientSocket, "SUCCESS", { "Message broadcast" });
//	}
//	else if (type == "WHISPER")
//	{
//		if (fields.size() != 3 || fields[1].empty() || !Packet::IsValidMessage(fields[2]))
//		{
//			SendPacket(ClientSocket, "ERROR", { "Invalid WHISPER packet format" });
//			return true;
//		}
//
//		WhisperToOne(ReadFds, ClientSocket, fields[1], fields[2]);
//	}
//	else if (type == "LIST")
//	{
//		if (fields.size() != 1)
//		{
//			SendPacket(ClientSocket, "ERROR", { "Invalid LIST packet format" });
//			return true;
//		}
//
//		SendUserList(ReadFds, ClientSocket);
//	}
//	else if (type == "HELP")
//	{
//		if (fields.size() != 1)
//		{
//			SendPacket(ClientSocket, "ERROR", { "Invalid HELP packet format" });
//			return true;
//		}
//
//		SendHelpMenu(ClientSocket);
//	}
//
//	else if (type == "QUIT")
//	{
//		if (fields.size() != 1)
//		{
//			SendPacket(ClientSocket, "ERROR", { "Invalid QUIT packet format" });
//			return true;
//		}
//
//		SendPacket(ClientSocket, "QUIT");
//		return false;
//	}
//	else {
//		SendPacket(ClientSocket, "ERROR", { "Unknown packet type: " + type });
//		return false;
//	}
//	return true;
//}
//
//int main(int argc, char** argv)
//{
//	int Port = PORT_NUMBER;
//	WSADATA WsaData;
//	SOCKET ServerSocket;
//	SOCKADDR_IN ServerAddr;
//	unsigned int Index;
//	int ClientLen = sizeof(SOCKADDR_IN);
//	SOCKET ClientSocket;
//	SOCKADDR_IN ClientAddr;
//	fd_set ReadFds, TempFds;
//	TIMEVAL Timeout; // struct timeval timeout;
//	char Message[BUFSIZE];
//	int Return;
//	if (2 == argc)
//	{
//		Port = atoi(argv[1]);
//	}
//	printf("Using port number : [%d]\n", Port);
//	if (WSAStartup(MAKEWORD(2, 2), &WsaData) != 0)
//	{
//		printf("WSAStartup() error!\n");
//		return 1;
//	}
//	ServerSocket = socket(AF_INET, SOCK_STREAM, 0);
//	if (INVALID_SOCKET == ServerSocket)
//	{
//		printf("socket() error\n");
//		return 1;
//	}
//	ServerAddr.sin_family = AF_INET;
//	ServerAddr.sin_port = htons(Port);
//	ServerAddr.sin_addr.s_addr = htonl(INADDR_ANY);
//	if (SOCKET_ERROR == bind(ServerSocket, (SOCKADDR*)&ServerAddr,
//		sizeof(ServerAddr)))
//	{
//		printf("bind() error\n");
//		return 1;
//	}
//	if (SOCKET_ERROR == listen(ServerSocket, 5))
//	{
//		printf("listen() error\n");
//		return 1;
//	}
//	FD_ZERO(&ReadFds);
//	FD_SET(ServerSocket, &ReadFds);
//	while (1)
//	{
//		TempFds = ReadFds;
//		Timeout.tv_sec = 5;
//		Timeout.tv_usec = 0;
//		if (SOCKET_ERROR == (Return = select(0, &TempFds, 0, 0, &Timeout)))
//		{ // Select() function returned error.
//			printf("select() error\n");
//			return 1;
//		}
//		if (0 == Return)
//		{ // Select() function returned by timeout.
//			printf("Select returned timeout.\n");
//		}
//		else if (0 > Return)
//		{
//			printf("Select returned error!\n");
//		}
//		else
//		{
//			for (Index = 0; Index < TempFds.fd_count; Index++)
//			{
//				if (TempFds.fd_array[Index] == ServerSocket)
//				{ // New connection requested by new client.
//					ClientSocket = accept(ServerSocket, (SOCKADDR*)&ClientAddr, &ClientLen);
//
//					// Check if the accept() call was successful
//					if (ClientSocket == INVALID_SOCKET)
//					{
//						printf("accept() failed: %d\n", WSAGetLastError());
//						continue;
//					}
//
//					if (ReadFds.fd_count >= FD_SETSIZE)
//					{
//						SendPacket(ClientSocket, "FAIL", { "Server is full" });
//						closesocket(ClientSocket);
//						continue;
//					}
//					FD_SET(ClientSocket, &ReadFds);
//					RecieveBuffers[ClientSocket] = ""; // Initialize buffer for the new client
//					printf("New Client Accepted : Socket Handle [%llu]\n",
//						ClientSocket);
//
//					send_welcome_message(ClientSocket);
//					session_info_message(ReadFds, ClientSocket); // send previous connected clients info to this new connected client.
//					send_notice_message(ReadFds, ClientSocket); // send this new connected client info to all previous connected clients.
//				}
//				else
//				{ // Something to read from socket.
//					memset(Message, '\0', BUFSIZE);
//					Return = recv(TempFds.fd_array[Index], Message, BUFSIZE, 0);
//					if (Return == 0)
//					{
//						DisconnectClient(ReadFds, TempFds.fd_array[Index]);
//					}
//					else if (Return == SOCKET_ERROR)
//					{
//						printf("recv() failed: %d\n", WSAGetLastError());
//
//						DisconnectClient(ReadFds, TempFds.fd_array[Index]);
//					}
//					else
//					{ // Message recevied.
//						SOCKET sender = TempFds.fd_array[Index];
//						std::string& buffer = RecieveBuffers[sender];
//						buffer.append(Message, Return);
//
//						std::string data;
//						bool ShouldDisconnect = false;
//
//						while(Packet::Extract(buffer, data)) {
//							if (data.size() + 2 > MAX_PACKET_SIZE || data.find(Packet::HEADER) != std::string::npos) {
//								SendPacket(sender, "ERROR", { "Packet size exceeds maximum allowed size or contains invalid header" });
//								continue;
//							}
//
//							if (!ProcessPacket(ReadFds, sender, data))
//							{
//								ShouldDisconnect = true;
//								break;
//							}
//						}
//						if (ShouldDisconnect)
//						{
//							DisconnectClient(ReadFds, sender);
//							continue;
//						}
//
//						// Prevent unlimited growth of the buffer in case of incomplete packets
//
//						if (buffer.size() >= MAX_PACKET_SIZE) {
//							buffer.clear();
//
//							SendPacket(sender, "ERROR", { "Buffer overflow: too much unprocessed data" });
//						}
//					}
//				}
//			}
//		}
//	}
//	WSACleanup();
//	return 0;
//}
//

// New implementation for now, before I start multithreading.
#include "ChatServer.h"
#include <cstdlib>

#define PORT_NUMBER 7890

int main(int argc, char** argv)
{
    int port = PORT_NUMBER;

    if (argc == 2)
        port = atoi(argv[1]);

    ChatServer server;

    if (!server.Init(port))
        return 1;

    server.Run();

    return 0;
}