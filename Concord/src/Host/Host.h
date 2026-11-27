#pragma once
#include <WinSock2.h>

class Host {
public:
	static void HostFunction();
	static void StartSocket();
	static void CloseSocket();

	static inline bool GetSocketOpen() { return socketOpen; }

public:
	static SOCKET hostSocket;
	static WSADATA wsaData;
	static sockaddr_in RecvAddr;
	static bool socketOpen;
};