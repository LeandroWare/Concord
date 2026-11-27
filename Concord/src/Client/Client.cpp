#include <iostream>
#include "../Utils/Log.h"
#include "Client.h"

std::string Client::hostAddress = "127.0.0.1";
SOCKET Client::clientSocket = INVALID_SOCKET;
WSAData Client::wsaData = { 0 };
bool Client::socketOpen = false;

void Client::ClientFunction() {
	std::cout << "Client Function Called!" << std::endl;
}

void Client::StartSocket() {
	if (socketOpen) { return; }

	// initialize winsocket
	int iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
	if (iResult != 0) { std::cerr << "WSAStartup Failed!!!" << std::endl; return; }

	// create socket
	clientSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (clientSocket == INVALID_SOCKET) { std::cerr << "Socket function failed!" << std::endl; return; }
	std::cout << "SOCKET FUNCTION SUCCEEDED!!" << std::endl;
	socketOpen = true;

	// receive datagram from host
	char RecvBuf[1024];
	int BufLen = 1024;

	struct sockaddr_in SenderAddr;
	int SenderAddrSize = sizeof(SenderAddr);

	CD_HOST_TRACE("Recebendo datagrama...");
	iResult = recvfrom(clientSocket, RecvBuf, BufLen, 0, (SOCKADDR*)&SenderAddr, &SenderAddrSize);
	if (iResult == SOCKET_ERROR) {
		CD_HOST_ERROR("recvfrom Failed with error: " + std::to_string(WSAGetLastError()));
		//CloseSocket();
		return;
	}

	CD_HOST_INFO("recvfrom SUCCESS!!");
	socketOpen = false;
}

void Client::CloseSocket() {
	if (!socketOpen) { return; }
	closesocket(clientSocket);
	WSACleanup();

	socketOpen = false;
}

void Client::TryGetPackage() {
	// receive datagram from host
	char RecvBuf[1024];
	int BufLen = 1024;

	struct sockaddr_in SenderAddr;
	int SenderAddrSize = sizeof(SenderAddr);

	CD_HOST_TRACE("Recebendo datagrama...");
	int iResult = recvfrom(clientSocket, RecvBuf, BufLen, 0, (SOCKADDR*)&SenderAddr, &SenderAddrSize);
	if (iResult == SOCKET_ERROR) {
		CD_HOST_ERROR("recvfrom Failed with error: " + std::to_string(WSAGetLastError()));
		//CloseSocket();
		return;
	}

	CD_HOST_INFO("recvfrom SUCCESS!!");
	socketOpen = false;
}
