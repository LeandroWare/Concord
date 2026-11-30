#include "AudioPlayer.h"
#include "../Utils/Log.h"

namespace {
	constexpr int SAMPLE_RATE = 48000;
	constexpr int CHANNELS = 2;
	constexpr int FRAME_SIZE = 960;
	constexpr int MAX_QUEUED_BYTES = SAMPLE_RATE * CHANNELS * sizeof(int16_t) * 150 / 1000; // ~150ms
}

bool AudioPlayer::Init() {
	if (m_stream) return true;

	int err = 0;
	m_decoder = opus_decoder_create(SAMPLE_RATE, CHANNELS, &err);
	if (err != OPUS_OK || !m_decoder) {
		CD_CLIENT_ERROR("Falha ao criar OpusDecoder.");
		return false;
	}

	SDL_AudioSpec spec = {};
	spec.format = SDL_AUDIO_S16;
	spec.channels = CHANNELS;
	spec.freq = SAMPLE_RATE;

	m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
	if (!m_stream) {
		CD_CLIENT_ERROR("Falha ao abrir SDL_AudioStream: " + std::string(SDL_GetError()));
		opus_decoder_destroy(m_decoder);
		m_decoder = nullptr;
		return false;
	}

	SDL_SetAudioStreamGain(m_stream, m_volume);
	SDL_ResumeAudioStreamDevice(m_stream);
	m_hasReceivedFirst = false;
	m_lastSeq = 0;
	return true;
}

void AudioPlayer::Shutdown() {
	if (m_stream) {
		SDL_DestroyAudioStream(m_stream);
		m_stream = nullptr;
	}
	if (m_decoder) {
		opus_decoder_destroy(m_decoder);
		m_decoder = nullptr;
	}
	m_hasReceivedFirst = false;
}

void AudioPlayer::OnPacketReceived(const AudioDatagram& pkt) {
	if (!m_stream || !m_decoder || pkt.payloadSize == 0 || pkt.payloadSize > sizeof(pkt.data)) return;

	int16_t pcmOut[FRAME_SIZE * CHANNELS];

	if (m_hasReceivedFirst) {
		if (pkt.seqNumber <= m_lastSeq) return; // descarta antigo ou duplicado

		// Se perdeu pacote no meio, usa PLC do Opus pra tampar sem dar estalo (máx 3 frames)
		uint32_t missing = pkt.seqNumber - m_lastSeq - 1;
		if (missing > 3) missing = 3;
		for (uint32_t i = 0; i < missing; i++) {
			int plcSamples = opus_decode(m_decoder, nullptr, 0, pcmOut, FRAME_SIZE, 0);
			if (plcSamples > 0) {
				SDL_PutAudioStreamData(m_stream, pcmOut, plcSamples * CHANNELS * sizeof(int16_t));
			}
		}
	}

	m_hasReceivedFirst = true;
	m_lastSeq = pkt.seqNumber;

	// Se acumulou mais de 150ms por lag na rede, limpa pra voltar pro tempo real
	if (SDL_GetAudioStreamQueued(m_stream) > MAX_QUEUED_BYTES) {
		SDL_ClearAudioStream(m_stream);
	}

	int samples = opus_decode(m_decoder, pkt.data, pkt.payloadSize, pcmOut, FRAME_SIZE, 0);
	if (samples > 0) {
		SDL_PutAudioStreamData(m_stream, pcmOut, samples * CHANNELS * sizeof(int16_t));
	}
}

void AudioPlayer::SetVolume(float volume) {
	m_volume = volume;
	if (m_stream) {
		SDL_SetAudioStreamGain(m_stream, m_volume);
	}
}
