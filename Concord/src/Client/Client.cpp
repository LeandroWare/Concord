#include <iostream>
#include "../Utils/Log.h"
#include "../Core/Core.h"
#include "Client.h"

#include <ws2ipdef.h>
#include <WS2tcpip.h>

SOCKET Client::clientSocket = INVALID_SOCKET;
WSAData Client::wsaData = { 0 };
sockaddr_in Client::RecvAddr;
std::atomic<bool> Client::socketOpen = false;
std::thread Client::t1;

int Client::currentFrameId;
std::vector<unsigned char> Client::frameBuffer;
tjhandle Client::decompressHandle;
Datagram Client::RecvData = {};
std::vector<unsigned char> Client::pixelBuffer;
int Client::receivedChunks = 0;
int Client::framesCapturados = 0;
int Client::framesPerdidos = 0;

SOCKET Client::audioSocket = INVALID_SOCKET;
std::thread Client::tAudio;
AudioPlayer Client::audioPlayer;

void Client::StartSocket(unsigned short port) {
	if (socketOpen) { return; }

	// initialize winsocket
	int iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
	if (iResult != 0) { std::cerr << "WSAStartup Failed!!!" << std::endl; return; }

	// create socket
	clientSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (clientSocket == INVALID_SOCKET) { std::cerr << "Socket function failed!" << std::endl; return; }
	CD_CLIENT_INFO("SOCKET FUNCTION SUCCEEDED!!");

	BOOL reuse = true;
	setsockopt(clientSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse));
	
	// bindar na porta
	RecvAddr.sin_family = AF_INET;
	RecvAddr.sin_port = htons(port);
	RecvAddr.sin_addr.s_addr = htonl(INADDR_ANY);
	
	bind(clientSocket, (SOCKADDR*)&RecvAddr, sizeof(RecvAddr));

	//int rcvbuf = 2097152; // 2mb
	//setsockopt(clientSocket, SOL_SOCKET, SO_RCVBUF, (const char*)&rcvbuf, sizeof(rcvbuf));
	
	ip_mreq mreq;
	inet_pton(AF_INET, "239.255.42.10", &mreq.imr_multiaddr);
	mreq.imr_interface.s_addr = htonl(INADDR_ANY);
	
	setsockopt(clientSocket, IPPROTO_IP, IP_ADD_MEMBERSHIP, (const char*)&mreq, sizeof(mreq));
	
	socketOpen = true;
	decompressHandle = tjInitDecompress();
	
	// TODO : DELETAR A THREAD QUANDO PARAR DE ASSISTIR OU SLA FECHAR O PROGRAMA
	t1 = std::thread(AsyncGetData);

	audioSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	setsockopt(audioSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse));

	sockaddr_in audioAddr = {};
	audioAddr.sin_family = AF_INET;
	audioAddr.sin_port = htons(port + 1); // áudio sempre em porta + 1
	audioAddr.sin_addr.s_addr = htonl(INADDR_ANY);
	bind(audioSocket, (SOCKADDR*)&audioAddr, sizeof(audioAddr));

	setsockopt(audioSocket, IPPROTO_IP, IP_ADD_MEMBERSHIP, (const char*)&mreq, sizeof(mreq));

	audioPlayer.Init();
	tAudio = std::thread(AsyncGetAudioData);
}

void Client::CloseSocket() {
	if (!socketOpen) { return; }
	socketOpen = false;

	closesocket(clientSocket);
	closesocket(audioSocket);
	clientSocket = INVALID_SOCKET;
	audioSocket = INVALID_SOCKET;

	if (t1.joinable()) t1.join();
	if (tAudio.joinable()) tAudio.join();

	audioPlayer.Shutdown();
	WSACleanup();
}

Datagram Client::TryGetPackage() {
	// receive datagram from host
	char RecvBuf[sizeof(Datagram)];
	int BufLen = sizeof(Datagram);

	struct sockaddr_in SenderAddr;
	int SenderAddrSize = sizeof(SenderAddr);

	//CD_HOST_TRACE("Recebendo datagrama...");
	int iResult = recvfrom(clientSocket, RecvBuf, BufLen, 0, (SOCKADDR*)&SenderAddr, &SenderAddrSize);

	memcpy(&RecvData, &RecvBuf, sizeof(RecvBuf));
	
	if (iResult == SOCKET_ERROR) {
		CD_CLIENT_ERROR("recvfrom Failed with error: " + std::to_string(WSAGetLastError()));
	}
	
	return RecvData;
	CD_CLIENT_INFO("recvfrom SUCCESS!!");

}

void Client::AsyncGetData() {
	while (socketOpen) {
		Datagram rawData = Client::TryGetPackage();
		if (!socketOpen) { return; }
		//CD_CLIENT_INFO("RECIEVED DATA: " + std::to_string(RecvData.jpegsize) + " | FRAME ID: " + std::to_string(RecvData.frameId) + " CURRENT: " + std::to_string(currentFrameId));
		if (rawData.frameId == currentFrameId  || rawData.frameId > currentFrameId) {
			if (rawData.frameId > currentFrameId) {
				if (RecvData.totalChunks > receivedChunks && receivedChunks > 0) {
					framesPerdidos++;
				}
				frameBuffer.clear();
				receivedChunks = 0;
				currentFrameId = RecvData.frameId;
			}
			RecvData = rawData;
    		
			frameBuffer.resize(RecvData.jpegsize + 1024);
			
			// adiciona o pedaço do bglh no bglh
			memcpy(frameBuffer.data() + RecvData.index * sizeof(RecvData.data), &RecvData.data, sizeof(RecvData.data));
			receivedChunks++;
			
			if (receivedChunks > RecvData.totalChunks) {
				frameBuffer.clear();
				receivedChunks = 0;
				framesPerdidos++;
				continue;
			}
			
			if (receivedChunks == RecvData.totalChunks) {
				// descompacta e exibe o frame
				// já temos o frame completo e podemos mostrar na tela
				// descomprimir o frameBuffer e aí fazer o update no sdl texture e mostrar na tela
				int a = 0, b = 0;
				if (pixelBuffer.size() != RecvData.width * RecvData.height * 4) {
					pixelBuffer.resize(RecvData.width * RecvData.height * 4);
				}
				if (tjDecompressHeader3(decompressHandle, frameBuffer.data(), RecvData.jpegsize, &RecvData.width, &RecvData.height, &a, &b) == 0) {
					if (tjDecompress2(decompressHandle, frameBuffer.data(), RecvData.jpegsize, pixelBuffer.data(), RecvData.width, RecvData.width * 4, RecvData.height, TJPF_BGRA, 0) == 0) {
						//SDL_UpdateTexture(screenTexture, nullptr, pixelBuffer.data(), RecvData.width * 4);
						Core::SetClientHasNewFrame(true);
						framesCapturados++;
					}else {
						CD_CLIENT_ERROR("ERROR DECOMPRESS 2: " + std::string(tjGetErrorStr2(decompressHandle)));
						//Client::CloseSocket();
						frameBuffer.clear();
						receivedChunks = 0;
					}
				}else {
					CD_CLIENT_ERROR("ERROR DECOMPRESS HEADER 3: " + std::string(tjGetErrorStr2(decompressHandle)));
					//Client::CloseSocket();
					frameBuffer.clear();
					receivedChunks = 0;
				}
    			
				frameBuffer.clear();
				receivedChunks = 0;
			}
		}
	}
}

void Client::SetVolume(float volume) {
	audioPlayer.SetVolume(volume);
}

void Client::AsyncGetAudioData() {
	AudioDatagram pkt = {};
	sockaddr_in senderAddr = {};
	int senderSize = sizeof(senderAddr);

	while (socketOpen) {
		int received = recvfrom(audioSocket, reinterpret_cast<char*>(&pkt), sizeof(AudioDatagram), 0, (SOCKADDR*)&senderAddr, &senderSize);
		if (!socketOpen) break;
		if (received == sizeof(AudioDatagram)) {
			audioPlayer.OnPacketReceived(pkt);
		}
	}
}


