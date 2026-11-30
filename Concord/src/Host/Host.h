#pragma once
#include <WinSock2.h>

class Host {
public:
	static void StartSocket();
	static void CloseSocket();
	static void SendPackage(unsigned short port, unsigned char* jpegBuf, unsigned long jpegSize, int width, int height);

	static inline bool GetSocketOpen() { return socketOpen; }

	// audio
	static void SendAudioPackage(unsigned short audioPort, const uint8_t* opusData, uint16_t size);
	static SOCKET audioSocket;
	static uint32_t audioSeqNumber;

public:
	static SOCKET hostSocket;
	static WSADATA wsaData;
	static sockaddr_in RecvAddr;
	static bool socketOpen;
	static uint32_t frameId; 
	static std::string hostIp;
};