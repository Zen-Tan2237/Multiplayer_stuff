//#include <iostream>
//#include <sstream>
//#include <string>
//#include <vector>
//#include "../../../Shared/NetworkUtils.h"
//#include "../../../Shared/Packet.h"
//#include <stdio.h>
//#include <string.h>
//#include <winsock2.h>
//#include <conio.h>
//#include <ws2tcpip.h> // for inet_pton()
///// Link with ws2_32.lib
//#pragma comment(lib, "Ws2_32.lib")
//#define BUFSIZE 1024
//#define PORT_NUMBER 7890
//#define IP_ADDRESS "127.0.0.1"
//
//constexpr size_t MAX_PACKET_SIZE = 4096;
//constexpr size_t MAX_INPUT_SIZE = Packet::MAX_MESSAGE_LENGTH;
//bool IsRunning = true;
//
//void ProcessPacket(const std::string& PacketData)
//{
//	auto fields = Packet::Parse(PacketData);
//
//	if (fields.empty())
//		return;
//
//	const std::string& type = fields[0];
//
//	if (type == "WELCOME" && fields.size() == 2)
//	{
//		printf("Welcome! Your ID is %s\n", fields[1].c_str());
//	}
//	else if (type == "INFO" && fields.size() == 2)
//	{
//		printf("User %s is already connected.\n", fields[1].c_str());
//	}
//	else if (type == "JOIN" && fields.size() == 2)
//	{
//		printf("New connection! ID is %s\n", fields[1].c_str());
//	}
//	else if (type == "LEAVE" && fields.size() == 2)
//	{
//		printf("User %s has disconnected.\n", fields[1].c_str());
//	}
//	else if (type == "CHAT" && fields.size() == 3)
//	{
//		printf("[%s]: %s\n", fields[1].c_str(), fields[2].c_str());
//	}
//	else if ((type == "SUCCESS" || type == "FAIL" || type == "ERROR") && fields.size() == 2)
//	{
//		printf("[%s] %s\n", type.c_str(), fields[1].c_str());
//	}
//	else if (type == "WHISPER" && fields.size() == 3)
//	{
//		printf("[WHISPER from %s]: %s\n", fields[1].c_str(), fields[2].c_str());
//	}
//	else if (type == "HELP" && fields.size() >= 2)
//	{
//		printf("\n========== HELP ==========\n");
//
//		for (size_t i = 1; i < fields.size(); ++i)
//		{
//			printf("%s\n", fields[i].c_str());
//		}
//
//		printf("==========================\n");
//	}
//	else if (type == "QUIT" && fields.size() == 1)
//	{
//		printf("Successfully disconnected. Goodbye!\n");
//		IsRunning = false;
//	}
//	else if (type == "LIST" && fields.size() >= 2)
//	{
//		printf("\n--- Connected Users (%zu) ---\n", fields.size() - 1);
//
//		for (size_t i = 1; i < fields.size(); ++i)
//		{
//			printf("Session ID: %s\n", fields[i].c_str());
//		}
//
//		printf("---------------------------\n");
//	}
//	else
//	{
//		printf("[ERROR] Invalid or unknown server packet.\n");
//	}
//}
//
//bool ProcessInput(SOCKET ConnectSocket, const std::string& Input)
//{
//	if (Input.empty())
//		return true;
//
//	// Normal chat message.
//	if (Input[0] != '/')
//	{
//		if(!Packet::IsValidMessage(Input))
//		{
//			printf("[ERROR] Invalid message. Ensure it is not empty, does not exceed %zu characters, and contains valid characters.\n", Packet::MAX_MESSAGE_LENGTH);
//			return true;
//		}
//
//		return Network::SendAll(ConnectSocket, Packet::Create("CHAT", { Input }));
//	}
//
//	std::istringstream Stream(Input);
//
//	std::string Command;
//	Stream >> Command;
//
//	if (Command == "/list" || Command == "/l" ||
//		Command == "/help" || Command == "/h" ||
//		Command == "/quit" || Command == "/q")
//	{
//		std::string Extra;
//
//		if (Stream >> Extra)
//		{
//			printf("[ERROR] Unexpected command arguments.\n");
//			return true;
//		}
//	}
//
//	if (Command == "/w" || Command == "/whisper")
//	{
//
//		std::string TargetID;
//		std::string Message;
//
//		Stream >> TargetID;
//
//		std::getline(Stream >> std::ws, Message);
//
//
//
//		if (TargetID.empty() || Packet::IsValidMessage(Message))
//		{
//			printf("[ERROR] Usage: /w <ID> <Message>\n");
//			return true;
//		}
//
//		return Network::SendAll(ConnectSocket, Packet::Create("WHISPER", { TargetID, Message }));
//	}
//	else if (Command == "/list" || Command == "/l")
//	{
//		return Network::SendAll(ConnectSocket,Packet::Create("LIST"));
//	}
//	else if (Command == "/quit" || Command == "/q")
//	{
//		return Network::SendAll(ConnectSocket, Packet::Create("QUIT"));
//	}
//	else if (Command == "/help" || Command == "/h")
//	{
//		return Network::SendAll(ConnectSocket, Packet::Create("HELP"));
//	}
//	else
//	{
//		printf("[ERROR] Unknown command.\n");
//	}
//
//	return true;
//}
//
//int main(int argc, char** argv)
//{
//	int Port = PORT_NUMBER;
//	char IPAddress[16] = IP_ADDRESS;
//	WSADATA WsaData;
//	SOCKET ConnectSocket;
//	SOCKADDR_IN ServerAddr;
//	int ClientLen = sizeof(SOCKADDR_IN);
//	fd_set ReadFds, TempFds;
//	TIMEVAL Timeout; // struct timeval timeout;
//	char Message[BUFSIZE];
//	
//	std::string InputBuffer;
//	std::string ReceiveBuffer;
//	int Return;
//	printf("Destination IP Address [%s], Port number [%d]\n", IPAddress, Port);
//	if (WSAStartup(MAKEWORD(2, 2), &WsaData) != 0)
//	{
//		printf("WSAStartup() error!");
//		return 1;
//	}
//	ConnectSocket = socket(AF_INET, SOCK_STREAM, 0);
//	if (INVALID_SOCKET == ConnectSocket)
//	{
//		printf("socket() error");
//		return 1;
//	}
//	///----------------------
//	/// The sockaddr_in structure specifies the address family,
//	/// IP address, and port of the server to be connected to.
//	ServerAddr.sin_family = AF_INET;
//	ServerAddr.sin_port = htons(Port);
//	inet_pton(AF_INET, IPAddress, &ServerAddr.sin_addr);
//	///----------------------
//	/// Connect to server.
//	Return = connect(ConnectSocket, (SOCKADDR*)&ServerAddr, sizeof(ServerAddr));
//	if (Return == SOCKET_ERROR)
//	{
//		closesocket(ConnectSocket);
//		printf("Unable to connect to server: %ld\n", WSAGetLastError());
//		WSACleanup();
//		return 1;
//	}
//	FD_ZERO(&ReadFds);
//	FD_SET(ConnectSocket, &ReadFds);
//	printf("Enter Message: ");
//	while (IsRunning)
//	{
//		if (_kbhit())
//		{
//			// why did the prisoner choose the bread over the key? because bread taste better than key
//			int key = _getch();
//
//
//			if (key == '\r' || key == '\n')
//			{
//				printf("\n");
//
//				if (!ProcessInput(ConnectSocket, InputBuffer))
//				{
//					printf("Failed to send message to server.\n");
//					break;
//				}
//
//				// Clear the input buffer once processed
//				InputBuffer.clear();
//				printf("Enter Message: ");
//			}
//			else if (key == '\b') // Handle backspace
//			{
//				if (!InputBuffer.empty())
//				{
//					InputBuffer.pop_back();
//					printf("\b \b"); // Move cursor back, print space, move cursor back again
//				}
//			}
//			else if (key == 0 || key == 224) // Handle special keys (arrows, function keys, etc.)
//			{
//				// Ignore special keys.
//				_getch(); // Consume the next character
//			}
//			// If printable character, add to input buffer and echo to console
//			else if (key >= 32 && key <= 126)
//			{
//				if (InputBuffer.size() < MAX_INPUT_SIZE)
//				{
//					InputBuffer += static_cast<char>(key);
//					putchar(key);
//				}
//			}
//		}
//
//		// Check for incoming data from the server
//		TempFds = ReadFds;
//
//		Timeout.tv_sec = 0;
//		Timeout.tv_usec = 1000;
//
//		Return = select(0, &TempFds, nullptr, nullptr, &Timeout);
//
//		if (Return == SOCKET_ERROR)
//		{
//			printf("\nselect() failed: %d\n", WSAGetLastError());
//			break;
//		}
//		if (Return > 0)
//		{
//			Return = recv(ConnectSocket, Message, BUFSIZE, 0);
//
//			if (Return == SOCKET_ERROR)
//			{
//				printf("\nrecv() failed: %d\n", WSAGetLastError());
//				break;
//			}
//
//			if (Return == 0)
//			{
//				printf("\nDisconnected from server.\n");
//				break;
//			}
//
//			ReceiveBuffer.append(Message, Return);
//
//			std::string data;
//
//			printf("\n");
//
//			while (Packet::Extract(ReceiveBuffer, data))
//			{
//				if (data.size() + 2 > MAX_PACKET_SIZE ||
//					data.find(Packet::HEADER) != std::string::npos)
//				{
//					printf("[ERROR] Invalid packet.\n");
//					continue;
//				}
//
//				ProcessPacket(data);
//
//				if (!IsRunning)
//				{
//					break;
//				}
//			}
//
//			if (ReceiveBuffer.size() >= MAX_PACKET_SIZE)
//			{
//				ReceiveBuffer.clear();
//				printf("[ERROR] Receive buffer limit exceeded.\n");
//			}
//
//			printf("Enter message: %s", InputBuffer.c_str());
//		}
//	}
//
//	closesocket(ConnectSocket);
//	WSACleanup();
//	return 0;
//}


#include "ChatClient.h"

#define PORT_NUMBER 7890
#define IP_ADDRESS "127.0.0.1"

int main(int argc, char** argv)
{
    ChatClient client;

    if (!client.Init(IP_ADDRESS, PORT_NUMBER))
        return 1;

    client.Run();

    return 0;
}