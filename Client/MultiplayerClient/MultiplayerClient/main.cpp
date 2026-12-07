#include <string>
#include <vector>
#include <unordered_map>
#include "../../../Shared/Packet.h"
#include "../../../Shared/NetworkUtils.h"
#include <stdio.h>
#include <string.h>
#include <winsock2.h>
#include <conio.h>
#include <ws2tcpip.h> // for inet_pton()
/// Link with ws2_32.lib
#pragma comment(lib, "Ws2_32.lib")
#define BUFSIZE 1024
#define PORT_NUMBER 7890
#define IP_ADDRESS "127.0.0.1"

std::unordered_map<SOCKET, std::string> RecieveBuffers; // Buffer for each socket to store incomplete packets
constexpr size_t MAX_PACKET_SIZE = 4096; // Define a maximum packet size to prevent buffer overflow

int main(int argc, char** argv)
{
	int Port = PORT_NUMBER;
	char IPAddress[16] = IP_ADDRESS;
	WSADATA WsaData;
	SOCKET ConnectSocket;
	SOCKADDR_IN ServerAddr;
	int ClientLen = sizeof(SOCKADDR_IN);
	fd_set ReadFds, TempFds;
	TIMEVAL Timeout; // struct timeval timeout;
	char Message[BUFSIZE];
	int MessageLen;
	int Return;
	printf("Destination IP Address [%s], Port number [%d]\n", IPAddress, Port);
	if (WSAStartup(MAKEWORD(2, 2), &WsaData) != 0)
	{
		printf("WSAStartup() error!");
		return 1;
	}
	ConnectSocket = socket(AF_INET, SOCK_STREAM, 0);
	if (INVALID_SOCKET == ConnectSocket)
	{
		printf("socket() error");
		return 1;
	}
	///----------------------
	/// The sockaddr_in structure specifies the address family,
	/// IP address, and port of the server to be connected to.
	ServerAddr.sin_family = AF_INET;
	ServerAddr.sin_port = htons(Port);
	inet_pton(AF_INET, IPAddress, &ServerAddr.sin_addr);
	///----------------------
	/// Connect to server.
	Return = connect(ConnectSocket, (SOCKADDR*)&ServerAddr, sizeof(ServerAddr));
	if (Return == SOCKET_ERROR)
	{
		closesocket(ConnectSocket);
		printf("Unable to connect to server: %ld\n", WSAGetLastError());
		WSACleanup();
		return 1;
	}
	FD_ZERO(&ReadFds);
	FD_SET(ConnectSocket, &ReadFds);
	printf("enter messages : ");
	memset(Message, '\0', BUFSIZE);
	MessageLen = 0;
	while (1)
	{
		if (_kbhit())
		{ // To check keyboard input.
			Message[MessageLen] = _getch();
			if (('\n' == Message[MessageLen]) || ('\r' == Message[MessageLen]))
			{ // Send the message to server.
				putchar('\n');
				MessageLen++;
				Message[MessageLen] = '\0';
				Return = send(ConnectSocket, Message, MessageLen, 0);
				if (Return == SOCKET_ERROR)
				{
					printf("send failed: %d\n", WSAGetLastError());
					closesocket(ConnectSocket);
					WSACleanup();
					return 1;
				}
				printf("Bytes Sent: %ld\n", Return);
				MessageLen = 0;
				memset(Message, '\0', BUFSIZE);
			}
			else
			{
				putchar(Message[MessageLen]);
				MessageLen++;
			}
		}
		else
		{
			TempFds = ReadFds;
			Timeout.tv_sec = 0;
			Timeout.tv_usec = 1000;
			if (SOCKET_ERROR == (Return = select(0, &TempFds, 0, 0, &Timeout)))
			{ // Select() function returned error.
				closesocket(ConnectSocket);
				printf("select() error\n");
				return 1;
			}
			else if (0 > Return)
			{
				printf("Select returned error!\n");
			}
			else if (0 < Return)
			{
				memset(Message, '\0', BUFSIZE);
				printf("Select Processed... Something to read\n");
				Return = recv(ConnectSocket, Message, BUFSIZE, 0);
				if (0 > Return)
				{ // recv() function returned error.
					closesocket(ConnectSocket);
					printf("Exceptional error :Socket Handle [%lld]\n", ConnectSocket);
					return 1;
				}
				else if (0 == Return)
				{ // Connection closed message has arrived.
					closesocket(ConnectSocket);
					printf("Connection closed :Socket Handle [%lld]\n", ConnectSocket);
					return 0;
				}
				else
				{ // Message received.
					printf("Bytes received : %d\n", Return);
					printf("Message received : %s\n", Message);
					printf("enter messages : ");
				}
			}
		}
	}
	closesocket(ConnectSocket);
	WSACleanup();
	return 0;
}
