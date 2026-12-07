#include <string>
#include <vector>
#include <unordered_map>
#include "../../../Shared/Packet.h"
#include "../../../Shared/NetworkUtils.h"
#include <stdio.h>
#include <string.h>
#include <winsock2.h>
/// Link with ws2_32.lib
#pragma comment(lib, "Ws2_32.lib")
#define BUFSIZE 1024
#define PORT_NUMBER 7890

std::unordered_map<SOCKET, std::string> RecieveBuffers; // Buffer for each socket to store incomplete packets
constexpr size_t MAX_PACKET_SIZE = 4096; // Define a maximum packet size to prevent buffer overflow

bool SendPacket(SOCKET ClientSocket, const std::string& Type, const std::vector<std::string>& Args = {}) {
	return Network::SendAll(ClientSocket, Packet::Create(Type, Args));
}

void BroadcastPacket(const fd_set& ReadFds, const std::string& Type, const std::vector<std::string>& Args = {}, SOCKET ExcludeSocket = INVALID_SOCKET) {
	for (unsigned int i = 0; i < ReadFds.fd_count; ++i) {
		SOCKET target = ReadFds.fd_array[i];

		if (target != ExcludeSocket) {
			SendPacket(target, Type, Args);
		}
	}
}

void send_welcome_message(SOCKET ClientSocket)
{
	SendPacket(ClientSocket, "WELCOME", { std::to_string(ClientSocket) });
}

void session_info_message(fd_set ReadFds, SOCKET ClientSocket)
{ // ClientSocket is socket descriptor for new incomer.
	for (unsigned int i = 0; i < ReadFds.fd_count; ++i)
	{
		SOCKET target = ReadFds.fd_array[i];
		if (target != ClientSocket) {
			SendPacket(ClientSocket, "INFO", { std::to_string(target) });
		}
	}
}
void send_notice_message(fd_set ReadFds, SOCKET ClientSocket)
// send info of new incomer to previous connected clients.
{
	BroadcastPacket(ReadFds, "JOIN", { std::to_string(ClientSocket) }, ClientSocket);
}
void send_to_all(fd_set ReadFds, char Message[], int MessageLength)
{
	int i;

	for (i = 1; i < ReadFds.fd_count; ++i)
	{
		send(ReadFds.fd_array[i], Message, MessageLength, 0);
	}
}

void whisper_to_one(fd_set ReadFds, char Message[], int MessageLength, SOCKET ClientSocket)
{
	int MsgPos;
	int FD_Index;
	char TargetSocket[BUFSIZE] = { 0 };
	char FailMessage[] = "<Fail to send a message>";
	int FailMessageLength = strlen(FailMessage);
	char SuccessMessage[BUFSIZE];
	int SuccessMessageLength;
	char WhisperMessage[BUFSIZE];
	int WhisperMessageLength;


	for (MsgPos = 1; MsgPos < MessageLength && MsgPos - 1 < BUFSIZE - 1; ++MsgPos)
	{
		if (' ' == Message[MsgPos])
			break;
		TargetSocket[MsgPos - 1] = Message[MsgPos];
	}
	TargetSocket[MsgPos - 1] = '\0';   // always terminated

	if (MsgPos >= MessageLength || Message[MsgPos] != ' ')
	{
		send(ClientSocket, FailMessage, FailMessageLength, 0);
		return;
	}

	for (FD_Index = 1; FD_Index < ReadFds.fd_count; ++FD_Index)
	{
		if (ReadFds.fd_array[FD_Index] == atoi(TargetSocket))
		{
			sprintf_s(WhisperMessage, "<Sender %llu sent:%s>", ClientSocket, &Message[MsgPos + 1]);
			WhisperMessageLength = strlen(WhisperMessage);
			send(ReadFds.fd_array[FD_Index], WhisperMessage, WhisperMessageLength, 0);

			sprintf_s(SuccessMessage, "<Message send to %s>", TargetSocket);
			SuccessMessageLength = strlen(SuccessMessage);
			send(ClientSocket, SuccessMessage, SuccessMessageLength, 0);

			break;
		}
	}
	if (FD_Index == ReadFds.fd_count)
	{
		send(ClientSocket, FailMessage, FailMessageLength, 0);
	}
}

void ProcessPacket(const fd_set& ReadFds, SOCKET ClientSocket, const std::string& PacketData) {
	std::vector<std::string> fields = Packet::Parse(PacketData);

	if (fields.empty() || fields[0].empty()) {
		SendPacket(ClientSocket, "ERROR", { "Invalid packet format" });
		return;
	}

	const std::string& type = fields[0];

	if (type == "CHAT") {
		if (fields.size() != 2 || fields[1].empty()) {
			SendPacket(ClientSocket, "ERROR", { "Invalid CHAT packet format" });
			return;
		}

		BroadcastPacket(ReadFds, "CHAT", { std::to_string(ClientSocket), fields[1] }, ClientSocket);
	}
	// For now, just handle CHAT packets.
	else {
		SendPacket(ClientSocket, "ERROR", { "Unknown packet type: " + type });
	}
}

int main(int argc, char** argv)
{
	int Port = PORT_NUMBER;
	WSADATA WsaData;
	SOCKET ServerSocket;
	SOCKADDR_IN ServerAddr;
	unsigned int Index;
	int ClientLen = sizeof(SOCKADDR_IN);
	SOCKET ClientSocket;
	SOCKADDR_IN ClientAddr;
	fd_set ReadFds, TempFds;
	TIMEVAL Timeout; // struct timeval timeout;
	char Message[BUFSIZE];
	int Return;
	if (2 == argc)
	{
		Port = atoi(argv[1]);
	}
	printf("Using port number : [%d]\n", Port);
	if (WSAStartup(MAKEWORD(2, 2), &WsaData) != 0)
	{
		printf("WSAStartup() error!\n");
		return 1;
	}
	ServerSocket = socket(AF_INET, SOCK_STREAM, 0);
	if (INVALID_SOCKET == ServerSocket)
	{
		printf("socket() error\n");
		return 1;
	}
	ServerAddr.sin_family = AF_INET;
	ServerAddr.sin_port = htons(Port);
	ServerAddr.sin_addr.s_addr = htonl(INADDR_ANY);
	if (SOCKET_ERROR == bind(ServerSocket, (SOCKADDR*)&ServerAddr,
		sizeof(ServerAddr)))
	{
		printf("bind() error\n");
		return 1;
	}
	if (SOCKET_ERROR == listen(ServerSocket, 5))
	{
		printf("listen() error\n");
		return 1;
	}
	FD_ZERO(&ReadFds);
	FD_SET(ServerSocket, &ReadFds);
	while (1)
	{
		TempFds = ReadFds;
		Timeout.tv_sec = 5;
		Timeout.tv_usec = 0;
		if (SOCKET_ERROR == (Return = select(0, &TempFds, 0, 0, &Timeout)))
		{ // Select() function returned error.
			printf("select() error\n");
			return 1;
		}
		if (0 == Return)
		{ // Select() function returned by timeout.
			printf("Select returned timeout.\n");
		}
		else if (0 > Return)
		{
			printf("Select returned error!\n");
		}
		else
		{
			for (Index = 0; Index < TempFds.fd_count; Index++)
			{
				if (TempFds.fd_array[Index] == ServerSocket)
				{ // New connection requested by new client.
					ClientSocket = accept(ServerSocket, (SOCKADDR*)&ClientAddr,
						&ClientLen);
					FD_SET(ClientSocket, &ReadFds);
					RecieveBuffers[ClientSocket] = ""; // Initialize buffer for the new client
					printf("New Client Accepted : Socket Handle [%llu]\n",
						ClientSocket);

					send_welcome_message(ClientSocket);
					session_info_message(ReadFds, ClientSocket); // send previous connected clients info to this new connected client.
					send_notice_message(ReadFds, ClientSocket); // send this new connected client info to all previous connected clients.
				}
				else
				{ // Something to read from socket.
					memset(Message, '\0', BUFSIZE);
					Return = recv(TempFds.fd_array[Index], Message, BUFSIZE, 0);
					if (0 == Return)
					{ // Connection closed message has arrived.
						RecieveBuffers.erase(TempFds.fd_array[Index]); // Remove buffer for the disconnected client
						closesocket(TempFds.fd_array[Index]);
						printf("Connection closed :Socket Handle [%llu]\n",
							TempFds.fd_array[Index]);
						FD_CLR(TempFds.fd_array[Index], &ReadFds);
					}
					else if (0 > Return)
					{ // recv() function returned error.
						RecieveBuffers.erase(TempFds.fd_array[Index]); // Remove buffer for the disconnected client
						closesocket(TempFds.fd_array[Index]);
						printf("Exceptional error :Socket Handle [%llu]\n",
							TempFds.fd_array[Index]);
						FD_CLR(TempFds.fd_array[Index], &ReadFds);
					}
					else
					{ // Message recevied.
						SOCKET sender = TempFds.fd_array[Index];
						std::string& buffer = RecieveBuffers[sender];
						buffer.append(Message, Return);

						std::string data;

						while(Packet::Extract(buffer, data)) {
							if (data.size() + 2 > MAX_PACKET_SIZE || data.find(Packet::HEADER) != std::string::npos) {
								SendPacket(sender, "ERROR", { "Packet size exceeds maximum allowed size or contains invalid header" });
								continue;
							}

							ProcessPacket(ReadFds, sender, data);
						}

						// Prevent unlimited growth of the buffer in case of incomplete packets

						if (buffer.size() > MAX_PACKET_SIZE) {
							buffer.clear();

							SendPacket(sender, "ERROR", { "Buffer overflow: too much unprocessed data" });
						}
					}
				}
			}
		}
	}
	WSACleanup();
	return 0;
}

