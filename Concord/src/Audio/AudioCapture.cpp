#include "AudioCapture.h"
#include "../Utils/Log.h"

#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <audiopolicy.h>
#include <wrl/client.h>
#include <opus/opus.h>
#include <set>

#pragma comment(lib, "mmdevapi.lib")
#pragma comment(lib, "ole32.lib")

using Microsoft::WRL::ComPtr;
using PacketCallback = std::function<void(const uint8_t* opusData, uint16_t size)>;

AudioCapture* AudioCapture::m_instance = new AudioCapture;
std::atomic<bool> AudioCapture::m_running{ false };
std::thread AudioCapture::m_thread;
PacketCallback AudioCapture::m_callback;

namespace {
	constexpr int SAMPLE_RATE = 48000;
	constexpr int CHANNELS = 2;
	constexpr int FRAME_SIZE = 960; // 20ms em 48kHz
	constexpr int SAMPLES_PER_FRAME = FRAME_SIZE * CHANNELS;

	// Handler COM obrigatório para o ActivateAudioInterfaceAsync
	class LoopbackCompletionHandler : public IActivateAudioInterfaceCompletionHandler, public IAgileObject {
	public:
		HANDLE completedEvent = nullptr;
		ComPtr<IAudioClient> audioClient;
		HRESULT activateResult = E_FAIL;

		LoopbackCompletionHandler() { completedEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr); }
		~LoopbackCompletionHandler() { if (completedEvent) CloseHandle(completedEvent); }

		ULONG STDMETHODCALLTYPE AddRef() override { return ++m_refCount; }
		ULONG STDMETHODCALLTYPE Release() override {
			ULONG count = --m_refCount;
			if (count == 0) delete this;
			return count;
		}
		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
			if (!ppv) return E_POINTER;
			if (riid == __uuidof(IUnknown) || riid == __uuidof(IActivateAudioInterfaceCompletionHandler)) {
				*ppv = static_cast<IActivateAudioInterfaceCompletionHandler*>(this);
				AddRef();
				return S_OK;
			}
			if (riid == __uuidof(IAgileObject)) {
				*ppv = static_cast<IAgileObject*>(this);
				AddRef();
				return S_OK;
			}
			*ppv = nullptr;
			return E_NOINTERFACE;
		}

		HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation* operation) override {
			HRESULT hrActivate = E_FAIL;
			ComPtr<IUnknown> punk;
			HRESULT hr = operation->GetActivateResult(&hrActivate, &punk);
			if (SUCCEEDED(hr) && SUCCEEDED(hrActivate) && punk) {
				punk.As(&audioClient);
			}
			activateResult = SUCCEEDED(hr) ? hrActivate : hr;
			SetEvent(completedEvent);
			return S_OK;
		}

	private:
		std::atomic<ULONG> m_refCount{ 1 };
	};

	std::string GetProcessExeName(DWORD pid) {
		HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
		if (!hProc) return "PID " + std::to_string(pid);
		char path[MAX_PATH] = {};
		DWORD size = MAX_PATH;
		std::string result = "PID " + std::to_string(pid);
		if (QueryFullProcessImageNameA(hProc, 0, path, &size)) {
			std::string fullPath(path);
			size_t slash = fullPath.find_last_of("\\/");
			result = (slash != std::string::npos) ? fullPath.substr(slash + 1) : fullPath;
		}
		CloseHandle(hProc);
		return result;
	}
}

std::vector<AudioAppInfo> AudioCapture::GetActiveAudioApps() {
	std::vector<AudioAppInfo> apps;
	HRESULT comHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

	ComPtr<IMMDeviceEnumerator> enumerator;
	ComPtr<IMMDevice> device;
	ComPtr<IAudioSessionManager2> sessionMgr;
	ComPtr<IAudioSessionEnumerator> sessionEnum;

	if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))) &&
		SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)) &&
		SUCCEEDED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, &sessionMgr)) &&
		SUCCEEDED(sessionMgr->GetSessionEnumerator(&sessionEnum))) {

		int count = 0;
		sessionEnum->GetCount(&count);
		std::set<DWORD> seenPids;

		for (int i = 0; i < count; i++) {
			ComPtr<IAudioSessionControl> ctrl;
			ComPtr<IAudioSessionControl2> ctrl2;
			if (SUCCEEDED(sessionEnum->GetSession(i, &ctrl)) && SUCCEEDED(ctrl.As(&ctrl2))) {
				DWORD pid = 0;
				if (SUCCEEDED(ctrl2->GetProcessId(&pid)) && pid != 0 && seenPids.insert(pid).second) {
					apps.push_back({ pid, GetProcessExeName(pid) });
				}
			}
		}
	}

	if (SUCCEEDED(comHr)) CoUninitialize();
	return apps;
}

bool AudioCapture::Start(uint32_t targetPid, bool includeOnly, PacketCallback onPacket) {
	if (m_running.load()) return false;
	if (m_thread.joinable()) m_thread.join();

	m_callback = std::move(onPacket);
	m_running.store(true);
	m_thread = std::thread(&AudioCapture::CaptureThread, m_instance, targetPid, includeOnly);
	return true;
}

void AudioCapture::Stop() {
	m_running.store(false);
	if (m_thread.joinable()) {
		m_thread.join();
	}
}

void AudioCapture::CaptureThread(uint32_t targetPid, bool includeOnly) {
	HRESULT comHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

	// Se pediu "Excluir" com PID 0, exclui o próprio Concord (captura o desktop inteiro sem eco)
	if (targetPid == 0 && !includeOnly) {
		targetPid = GetCurrentProcessId();
	}

	AUDIOCLIENT_ACTIVATION_PARAMS params = {};
	params.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
	params.ProcessLoopbackParams.TargetProcessId = targetPid;
	params.ProcessLoopbackParams.ProcessLoopbackMode = includeOnly
		? PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE
		: PROCESS_LOOPBACK_MODE_EXCLUDE_TARGET_PROCESS_TREE;

	PROPVARIANT prop = {};
	prop.vt = VT_BLOB;
	prop.blob.cbSize = sizeof(params);
	prop.blob.pBlobData = reinterpret_cast<BYTE*>(&params);

	ComPtr<LoopbackCompletionHandler> handler;
	handler.Attach(new LoopbackCompletionHandler());

	ComPtr<IActivateAudioInterfaceAsyncOperation> asyncOp;
	HRESULT hr = ActivateAudioInterfaceAsync(
		VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK,
		__uuidof(IAudioClient),
		&prop,
		handler.Get(),
		&asyncOp
	);

	if (FAILED(hr)) {
		CD_HOST_ERROR("ActivateAudioInterfaceAsync falhou!");
		m_running.store(false);
		if (SUCCEEDED(comHr)) CoUninitialize();
		return;
	}

	WaitForSingleObject(handler->completedEvent, 5000);
	if (FAILED(handler->activateResult) || !handler->audioClient) {
		CD_HOST_ERROR("Falha ao ativar Process Loopback (verifique o PID/SDK).");
		m_running.store(false);
		if (SUCCEEDED(comHr)) CoUninitialize();
		return;
	}

	ComPtr<IAudioClient> audioClient = handler->audioClient;

	WAVEFORMATEX wfx = {};
	wfx.wFormatTag = WAVE_FORMAT_PCM;
	wfx.nChannels = CHANNELS;
	wfx.nSamplesPerSec = SAMPLE_RATE;
	wfx.wBitsPerSample = 16;
	wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
	wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

	DWORD flags = AUDCLNT_STREAMFLAGS_LOOPBACK
		| AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
		| AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY
		| AUDCLNT_STREAMFLAGS_EVENTCALLBACK;

	hr = audioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 0, 0, &wfx, nullptr);
	HANDLE sampleEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
	ComPtr<IAudioCaptureClient> captureClient;

	if (FAILED(hr) || !sampleEvent ||
		FAILED(audioClient->SetEventHandle(sampleEvent)) ||
		FAILED(audioClient->GetService(IID_PPV_ARGS(&captureClient)))) {
		CD_HOST_ERROR("Falha ao inicializar IAudioClient para captura.");
		if (sampleEvent) CloseHandle(sampleEvent);
		m_running.store(false);
		if (SUCCEEDED(comHr)) CoUninitialize();
		return;
	}

	int opusErr = 0;
	OpusEncoder* encoder = opus_encoder_create(SAMPLE_RATE, CHANNELS, OPUS_APPLICATION_AUDIO, &opusErr);
	opus_encoder_ctl(encoder, OPUS_SET_BITRATE(96000)); // 96 kbps estéreo

	audioClient->Start();

	std::vector<int16_t> pcmAccum;
	pcmAccum.reserve(SAMPLES_PER_FRAME * 4);
	uint8_t opusOut[512];

	while (m_running.load()) {
		WaitForSingleObject(sampleEvent, 25);

		UINT32 packetLength = 0;
		while (SUCCEEDED(captureClient->GetNextPacketSize(&packetLength)) && packetLength > 0) {
			BYTE* pData = nullptr;
			UINT32 numFrames = 0;
			DWORD bufFlags = 0;

			if (SUCCEEDED(captureClient->GetBuffer(&pData, &numFrames, &bufFlags, nullptr, nullptr))) {
				size_t sampleCount = static_cast<size_t>(numFrames) * CHANNELS;
				if (bufFlags & AUDCLNT_BUFFERFLAGS_SILENT) {
					pcmAccum.insert(pcmAccum.end(), sampleCount, 0);
				}
				else {
					const int16_t* samples = reinterpret_cast<const int16_t*>(pData);
					pcmAccum.insert(pcmAccum.end(), samples, samples + sampleCount);
				}
				captureClient->ReleaseBuffer(numFrames);
			}

			// Assim que acumular 20ms (960 frames), comprime no Opus e dispara o envio
			while (pcmAccum.size() >= SAMPLES_PER_FRAME) {
				int encodedBytes = opus_encode(encoder, pcmAccum.data(), FRAME_SIZE, opusOut, sizeof(opusOut));
				if (encodedBytes > 0 && m_callback) {
					m_callback(opusOut, static_cast<uint16_t>(encodedBytes));
				}
				pcmAccum.erase(pcmAccum.begin(), pcmAccum.begin() + SAMPLES_PER_FRAME);
			}
		}
	}

	audioClient->Stop();
	opus_encoder_destroy(encoder);
	CloseHandle(sampleEvent);
	if (SUCCEEDED(comHr)) CoUninitialize();
}