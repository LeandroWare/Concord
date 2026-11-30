#pragma once
#include <SDL3/SDL.h>
#include <opus/opus.h>
#include "../Core/Core.h"

class AudioPlayer {
public:
	bool Init();
	void Shutdown();
	void OnPacketReceived(const AudioDatagram& pkt);
	void SetVolume(float volume);

private:
	SDL_AudioStream* m_stream = nullptr;
	OpusDecoder* m_decoder = nullptr;
	uint32_t m_lastSeq = 0;
	bool m_hasReceivedFirst = false;
	float m_volume = 1.0f;
};