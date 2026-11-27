#pragma once
#include <WinSock2.h>
#include <string>

class Client {
public:
	static void ClientFunction();
	static void StartSocket(unsigned short port);
	static void CloseSocket();
	static char* TryGetPackage();

	static inline bool GetSocketOpen() { return socketOpen; }

public:
	static SOCKET clientSocket;
	static WSADATA wsaData;
	static sockaddr_in RecvAddr;
	static bool socketOpen;
};
