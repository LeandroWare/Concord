#pragma once
#include <WinSock2.h>
#include <string>
#include <thread>
#include <turbojpeg.h>
#include <vector>
#include "../Audio/AudioPlayer.h"

class Client {
public:
	static void StartSocket(unsigned short port);
	static void CloseSocket();
	static Datagram TryGetPackage();

	static inline bool GetSocketOpen() { return socketOpen; }
	static void SetVolume(float volume);

private:
	static void AsyncGetData();

public:
	static SOCKET clientSocket;
	static WSADATA wsaData;
	static sockaddr_in RecvAddr;
	static std::atomic<bool> socketOpen;
	static std::thread t1;
	
	// da leitura da thread
	static int currentFrameId;
	static std::vector<unsigned char> frameBuffer;
	static tjhandle decompressHandle;
	static std::vector<unsigned char> pixelBuffer;
	static Datagram RecvData;
	static int receivedChunks;
	
	//info
	static int framesCapturados;
	static int framesPerdidos;

	//audio
	static SOCKET audioSocket;
	static std::thread tAudio;
	static AudioPlayer audioPlayer;
	static void AsyncGetAudioData();
};
