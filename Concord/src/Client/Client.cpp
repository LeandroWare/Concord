#include <iostream>
#include "../Utils/Log.h"
#include "../Core/Core.h"
#include "Client.h"

SOCKET Client::clientSocket = INVALID_SOCKET;
WSAData Client::wsaData = { 0 };
sockaddr_in Client::RecvAddr;
bool Client::socketOpen = false;
std::thread Client::t1;

int Client::currentFrameId;
std::vector<unsigned char> Client::frameBuffer;
tjhandle Client::decompressHandle;
Datagram Client::RecvData = {};
std::vector<unsigned char> Client::pixelBuffer;
int Client::receivedChunks = 0;

void Client::ClientFunction() {
	std::cout << "Client Function Called!" << std::endl;
}

void Client::StartSocket(unsigned short port) {
	if (socketOpen) { return; }

	// initialize winsocket
	int iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
	if (iResult != 0) { std::cerr << "WSAStartup Failed!!!" << std::endl; return; }

	// create socket
	clientSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (clientSocket == INVALID_SOCKET) { std::cerr << "Socket function failed!" << std::endl; return; }
	std::cout << "SOCKET FUNCTION SUCCEEDED!!" << std::endl;

	// bindar na porta
	RecvAddr.sin_family = AF_INET;
	RecvAddr.sin_port = htons(port);
	bind(clientSocket, (SOCKADDR*)&RecvAddr, sizeof(RecvAddr));

	int rcvbuf = 2097152; // 2mb
	setsockopt(clientSocket, SOL_SOCKET, SO_RCVBUF, (const char*)&rcvbuf, sizeof(rcvbuf));
	
	socketOpen = true;
	decompressHandle = tjInitDecompress();
	
	// TODO : DELETAR A THREAD QUANDO PARAR DE ASSISTIR OU SLA FECHAR O PROGRAMA
	t1 = std::thread(AsyncGetData);
}

void Client::CloseSocket() {
	if (!socketOpen) { return; }
	closesocket(clientSocket);
	WSACleanup();

	socketOpen = false;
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
		CD_HOST_ERROR("recvfrom Failed with error: " + std::to_string(WSAGetLastError()));
	}
	
	return RecvData;
	CD_HOST_INFO("recvfrom SUCCESS!!");

}

void Client::AsyncGetData() {
	while (1) {
		RecvData = Client::TryGetPackage();
		CD_CLIENT_INFO("RECIEVED DATA: " + std::to_string(RecvData.jpegsize) + " | FRAME ID: " + std::to_string(RecvData.frameId) + " CURRENT: " + std::to_string(currentFrameId));
		if (RecvData.frameId == currentFrameId || currentFrameId == -1 || RecvData.frameId > currentFrameId) {
			if (currentFrameId == -1 || RecvData.frameId > currentFrameId) {
				frameBuffer.clear();
				receivedChunks = 0;
				currentFrameId = RecvData.frameId;
			}
    		
			frameBuffer.resize(RecvData.jpegsize + 1024);
    		
			if (RecvData.lastFrame) {
				// adiciona o pedaço do bglh no bglh
				memcpy(frameBuffer.data() + RecvData.index * sizeof(RecvData.data), &RecvData.data, sizeof(RecvData.data));
				receivedChunks++;
    			
				/*if (receivedChunks < RecvData.totalChunks) {
					frameBuffer.clear();
					currentFrameId = -1;
					receivedChunks = 0;
					continue;
				}*/
				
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
					}else {
						CD_CORE_ERROR("ERROR DECOMPRESS 2: " + std::string(tjGetErrorStr2(decompressHandle)));
						//Client::CloseSocket();
						frameBuffer.clear();
						currentFrameId = -1;
						receivedChunks = 0;
					}
				}else {
					CD_CORE_ERROR("ERROR DECOMPRESS HEADER 3: " + std::string(tjGetErrorStr2(decompressHandle)));
					//Client::CloseSocket();
					frameBuffer.clear();
					currentFrameId = -1;
					receivedChunks = 0;
				}
    			
				frameBuffer.clear();
				currentFrameId = -1;
				receivedChunks = 0;
			}else {
				// adiciona o pedaço do bglh no bglh
				memcpy(frameBuffer.data() + RecvData.index * sizeof(RecvData.data), &RecvData.data, sizeof(RecvData.data));
				receivedChunks++;
			}
		}
	}
}
