#include <iostream>
#include <WS2tcpip.h>
#include "../Utils/Log.h"
#include "Host.h"
#include "../Core/Core.h"

SOCKET Host::hostSocket = INVALID_SOCKET;
WSAData Host::wsaData = {0};
sockaddr_in Host::RecvAddr;
bool Host::socketOpen = false;
uint32_t Host::frameId = 0;
std::string Host::hostIp = "192.168.1.1";

SOCKET Host::audioSocket = INVALID_SOCKET;
uint32_t Host::audioSeqNumber = 0;

void Host::StartSocket() {
	if (socketOpen) { return; }
	
	// initialize winsocket
	int iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
	if (iResult != 0) { CD_HOST_ERROR("WSAStartup Failed!!!" + std::to_string(iResult)); return; }

	// create socket
	hostSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (hostSocket == INVALID_SOCKET) { CD_HOST_ERROR("Socket function failed!"); return; }
	
	int ttl = 1;
	setsockopt(hostSocket, IPPROTO_IP, IP_MULTICAST_TTL, (const char*)&ttl, sizeof(ttl));
	
	in_addr addr = {};
	inet_pton(AF_INET, hostIp.c_str(), &addr.s_addr);
	setsockopt(hostSocket, IPPROTO_IP, IP_MULTICAST_IF, (const char*)&addr, sizeof(addr));
	
	CD_HOST_INFO("SOCKET FUNCTION SUCCEEDED!!");
	
	// audio
	audioSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	setsockopt(audioSocket, IPPROTO_IP, IP_MULTICAST_TTL, (const char*)&ttl, sizeof(ttl));
	setsockopt(audioSocket, IPPROTO_IP, IP_MULTICAST_IF, (const char*)&addr, sizeof(addr));
	audioSeqNumber = 0;

	socketOpen = true;
}

void Host::CloseSocket() {
	if (!socketOpen) { return; }
	closesocket(hostSocket);
	closesocket(audioSocket);
	audioSocket = INVALID_SOCKET;
	WSACleanup();

	socketOpen = false;
}

void Host::SendPackage(unsigned short port, unsigned char* jpegBuf, unsigned long jpegSize, int width, int height){
	// send test data
	char SendBuf[sizeof(Datagram)];
	int BufLen = sizeof(Datagram);
	Datagram datagramaToSend = {};
	
	// montar o datagrama
	datagramaToSend.width = width;
	datagramaToSend.height = height;
	datagramaToSend.jpegsize = jpegSize;
	datagramaToSend.frameId = Host::frameId;

	RecvAddr.sin_family = AF_INET;
	RecvAddr.sin_port = htons(port);
	inet_pton(AF_INET, "239.255.42.10", &RecvAddr.sin_addr);
	
	int fors = (jpegSize + 1023) / 1024;
	datagramaToSend.totalChunks = fors;
	for (int i = 0; i < fors; i++) {
		// último datagrama desse frame???
		datagramaToSend.lastFrame = i+1 == fors;
		datagramaToSend.index = i;
		
		memcpy(&datagramaToSend.data, &jpegBuf[sizeof(datagramaToSend.data) * i], min(1024, jpegSize - 1024 * i));
		
		// os reais bytes pra mandar
		memcpy(&SendBuf, &datagramaToSend, sizeof(Datagram));

		// send datagram to the reciever
		//CD_HOST_TRACE("Enviando datagrama...");
		int iResult = sendto(hostSocket, SendBuf, BufLen, 0, (SOCKADDR*)&RecvAddr, sizeof(RecvAddr));
		if (iResult == SOCKET_ERROR) {
			CD_HOST_ERROR("sendto Failer with error: " + std::to_string(WSAGetLastError()));
			//CloseSocket();
			return;
		}

		//CD_HOST_INFO("sendto SUCCESS!!");
	}
	frameId++;
}

void Host::SendAudioPackage(unsigned short audioPort, const uint8_t* opusData, uint16_t size) {
	if (!socketOpen || audioSocket == INVALID_SOCKET || size > sizeof(AudioDatagram::data)) return;

	AudioDatagram pkt = {};
	pkt.seqNumber = audioSeqNumber++;
	pkt.payloadSize = size;
	memcpy(pkt.data, opusData, size);

	sockaddr_in destAddr = {};
	destAddr.sin_family = AF_INET;
	destAddr.sin_port = htons(audioPort);
	inet_pton(AF_INET, "239.255.42.10", &destAddr.sin_addr);

	sendto(audioSocket, reinterpret_cast<const char*>(&pkt), sizeof(AudioDatagram), 0, (SOCKADDR*)&destAddr, sizeof(destAddr));
}
