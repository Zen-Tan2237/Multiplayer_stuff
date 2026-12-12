#pragma once

#include <winsock2.h>
#include <string>
#include <vector>

class ChatClient
{
public:
    ChatClient();
    ~ChatClient();

    bool Init(const std::string& IPAddress, int Port);
    void Run();
    void Shutdown();

private:
    static constexpr size_t BUFFER_SIZE = 1024;
    static constexpr size_t MAX_PACKET_SIZE = 4096;

    SOCKET connectSocket;
    fd_set readFds;

    bool isRunning;
    bool wsaInitialised;

    std::string inputBuffer;
    std::string receiveBuffer;

    std::string username;

    // Input management
    bool HandleKeyboard();
    bool ProcessInput(const std::string& Input);

    // Packet management
    bool SendPacket(const std::string& Type, const std::vector<std::string>& Args = {});
    void ProcessPacket(const std::string& PacketData);
    bool ReceiveData();

    // Console
    void PrintPrompt();
	void ClearPrompt();
};