#pragma once
#include <WinSock2.h>
#include <string>

class Client {
public:
	static void ClientFunction();
	static void StartSocket();
	static void CloseSocket();
	static void TryGetPackage();

	static inline void SetHostAddress(std::string ip) { hostAddress = ip; }
	static inline std::string GetHostAddress() { return hostAddress; }
	static inline bool GetSocketOpen() { return socketOpen; }

public:
	static std::string hostAddress;
	static SOCKET clientSocket;
	static WSADATA wsaData;
	static sockaddr_in RecvAddr;
	static bool socketOpen;
};
