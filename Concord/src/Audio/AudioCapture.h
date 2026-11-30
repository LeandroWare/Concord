#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <functional>

struct AudioAppInfo {
	uint32_t pid = 0;
	std::string name;
};

class AudioCapture {
public:
	AudioCapture() { m_instance = this; }
	~AudioCapture() { Stop(); }

	using PacketCallback = std::function<void(const uint8_t* opusData, uint16_t size)>;

	static std::vector<AudioAppInfo> GetActiveAudioApps();

	// includeOnly = true  ==> captura SÓ o app escolhido
	// includeOnly = false ==> captura TUDO MENOS o app escolhido
	static bool Start(uint32_t targetPid, bool includeOnly, PacketCallback onPacket);
	static void Stop();
	bool IsRunning() const { return m_running.load(); }

private:
	void CaptureThread(uint32_t targetPid, bool includeOnly);

	static std::atomic<bool> m_running;
	static std::thread m_thread;
	static PacketCallback m_callback;
	static AudioCapture* m_instance;
};