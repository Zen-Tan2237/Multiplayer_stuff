#pragma once

#include <WinSock2.h>
#include <string>

namespace Network {
	inline bool SendAll(SOCKET socket, const std::string& data) {
		size_t totalSent = 0;

		while (totalSent < data.size()) {
			int sent = send(socket, data.c_str() + totalSent, static_cast<int>(data.size() - totalSent), 0);
			if (sent == SOCKET_ERROR) {
				return false; // Error occurred while sending
			}
			totalSent += sent;
		}
		
		return true; // All data sent successfully
	}
}