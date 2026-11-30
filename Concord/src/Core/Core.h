#pragma once

/// isso tudo é oq é mandado pela rede, aí agnt descompacta mais fácil do q pegar por indice
struct Datagram {
	char data[1024]; // 1024 - 12 = 1012 'na teoria'
	int width; // 4 bytes
	int height; // 4 bytes
	uint32_t jpegsize; // 4 bytes
	bool lastFrame = false; // 4 bytes
	int index = 0; //4 bytes
	int frameId = 0; // 4 bytes
	int totalChunks = 0;
};

struct AudioDatagram {
	uint32_t seqNumber = 0;
	uint16_t payloadSize = 0;
	uint8_t data[512]; // 20ms de Opus ~160-320 bytes
};

class Core {
public:
	Core() = default;

	~Core() = default;

	static inline void SetClientHasNewFrame(bool has) { clientHasNewFrame = has; }
	static inline bool GetClientHasNewFrame() { return clientHasNewFrame; };
	
public:
	static bool clientHasNewFrame;
};
