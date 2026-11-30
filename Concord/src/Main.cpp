#define SDL_MAIN_USE_CALLBACKS 1  /* use the callbacks instead of main() */

#include <iostream>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>
#include <imgui_internal.h>

#include <turbojpeg.h>

#include "Core/Core.h"
#include "Host/Host.h"
#include "Client/Client.h"
#include "Audio/AudioCapture.h"

#include "Utils/Log.h"

/* We will use this renderer to draw into this window every frame. */
static SDL_Window* window = NULL;
static SDL_Renderer* renderer = NULL;

ID3D11Device* d3d11Device;
IDXGIDevice* dxgiDevice = nullptr;
ID3D11DeviceContext* deviceContext;
IDXGIAdapter* idxgiAdapter;
IDXGIOutput* idxgiOutput;
IDXGIOutput1* idxgiOutput1;
IDXGIOutputDuplication* dxgiOutputDuplication;
ID3D11Texture2D* stagingTexture;
DXGI_OUTDUPL_DESC outdupldesc = {};

SDL_Texture* screenTexture = nullptr;

tjhandle TURBOHandle;
tjhandle decompressHandle;

std::vector<unsigned char> frameBuffer = {};
int lastIndex = -1;
int currentFrameId = -1;

int quality = 20;
int scale = 2;
int outputIndex = 0;
int porta = 27015;

int frameInterval = 33;
Uint64 lastSendTime = 0;

//audio
std::vector<AudioAppInfo> audioApps;
int selectedAudioAppIdx = -1;
bool audioIncludeOnly = false;
bool enableAudio = true;
float clientVolume = 1.0f;

static void RegisterConcordIniHandler() {
	ImGuiSettingsHandler handler;
	handler.TypeName = "Concord";
	handler.TypeHash = ImHashStr("Concord");
	handler.ReadOpenFn = [](ImGuiContext*, ImGuiSettingsHandler*, const char* name) -> void* {
		return (strcmp(name, "Settings") == 0) ? (void*)1 : nullptr;
		};
	handler.ReadLineFn = [](ImGuiContext*, ImGuiSettingsHandler*, void*, const char* line) {
		int valInt = 0;
		float valFloat = 0.0f;
		if (sscanf_s(line, "Quality=%d", &valInt) == 1)       quality = (valInt < 1) ? 1 : (valInt > 100 ? 100 : valInt);
		else if (sscanf_s(line, "Scale=%d", &valInt) == 1)    scale = (valInt < 1) ? 1 : valInt;
		else if (sscanf_s(line, "Interval=%d", &valInt) == 1) frameInterval = (valInt < 1) ? 1 : valInt;
		else if (sscanf_s(line, "Volume=%f", &valFloat) == 1) {
			clientVolume = (valFloat < 0.0f) ? 0.0f : (valFloat > 2.0f ? 2.0f : valFloat);
			Client::SetVolume(clientVolume);
		}
		};
	handler.WriteAllFn = [](ImGuiContext*, ImGuiSettingsHandler* h, ImGuiTextBuffer* buf) {
		buf->appendf("[%s][Settings]\n", h->TypeName);
		buf->appendf("Quality=%d\n", quality);
		buf->appendf("Scale=%d\n", scale);
		buf->appendf("Interval=%d\n", frameInterval);
		buf->appendf("Volume=%.2f\n\n", clientVolume);
		};
	ImGui::AddSettingsHandler(&handler);
}

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[])
{
	for (int i = 1; i < argc; i++) {
		std::string arg = argv[i];
		if (arg == "--ip" && i + 1 < argc) Host::hostIp = argv[++i];
		else if (arg == "--port" && i + 1 < argc) porta = std::atoi(argv[++i]);
		else if (arg == "--interval" && i + 1 < argc) {
			int val = std::atoi(argv[++i]);
			frameInterval = (val > 0) ? val : 1;
		}
		else if (arg == "--quality" && i + 1 < argc) {
			int val = std::atoi(argv[++i]);
			quality = (val < 1) ? 1 : (val > 100 ? 100 : val);
		}
		else if (arg == "--scale" && i + 1 < argc) {
			int val = std::atoi(argv[++i]);
			scale = (val > 1) ? val : 2;
		}
		else if (arg == "--screen" && i + 1 < argc) {
			int val = std::atoi(argv[++i]);
			outputIndex = (val >= 0) ? val : 0;
		}
	}

    // Teste do log
    Concord::Log::Init();
    CD_CORE_INFO("CONCORD INITIALIZED");

    SDL_SetAppMetadata("Example Renderer Clear", "1.0", "com.example.renderer-clear");

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    float main_scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    SDL_WindowFlags window_flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY;

    if (!SDL_CreateWindowAndRenderer("Concord Application", (int)(1280 * main_scale), (int)(720 * main_scale), window_flags, &window, &renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    SDL_SetRenderVSync(renderer, 1);

    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_ShowWindow(window);

    //SDL_SetRenderLogicalPresentation(renderer, 640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    // setup imgui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls
	
    RegisterConcordIniHandler();
	ImGui::LoadIniSettingsFromDisk(io.IniFilename);

    // Setup Dear ImGui style
    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();
    //style.FontSizeBase = 16.0f;           // Default to 13.0f when unspecified, which allows crisp legacy font for non-4K screens.
    style.FrameRounding = 3.0f;
    style.GrabRounding = 3.0f;

    // Setup scaling
    style.ScaleAllSizes(main_scale);        // Bake a fixed style scale. (until we have a solution for dynamic style scaling, changing this requires resetting Style + calling this again)
    style.FontScaleDpi = main_scale;        // Set initial font scale. (in docking branch: using io.ConfigDpiScaleFonts=true automatically overrides this for every window depending on the current monitor)

    // Setup Platform/Renderer backends
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    // Preparando o DXGI
    D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, 0, 0, nullptr, 0, D3D11_SDK_VERSION, &d3d11Device, nullptr, &deviceContext);

    d3d11Device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDevice);

    dxgiDevice->GetAdapter(&idxgiAdapter);

    idxgiAdapter->EnumOutputs(outputIndex, &idxgiOutput);

    idxgiOutput->QueryInterface(&idxgiOutput1);

    idxgiOutput1->DuplicateOutput(d3d11Device, &dxgiOutputDuplication);

    
    dxgiOutputDuplication->GetDesc(&outdupldesc);

    D3D11_TEXTURE2D_DESC text2dDesc = {};
    text2dDesc.Usage = D3D11_USAGE_STAGING;
    text2dDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    text2dDesc.BindFlags = 0;
    text2dDesc.Width = outdupldesc.ModeDesc.Width;
    text2dDesc.Height = outdupldesc.ModeDesc.Height;
    text2dDesc.Format = outdupldesc.ModeDesc.Format;
    text2dDesc.MipLevels = 1;
    text2dDesc.ArraySize = 1;
    text2dDesc.SampleDesc.Count = 1;
    text2dDesc.SampleDesc.Quality = 0;
    text2dDesc.MiscFlags = 0;
    d3d11Device->CreateTexture2D(&text2dDesc, nullptr, &stagingTexture);

    screenTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_BGRA32, SDL_TEXTUREACCESS_STREAMING, outdupldesc.ModeDesc.Width, outdupldesc.ModeDesc.Height);

    TURBOHandle = tjInitCompress();
	decompressHandle = tjInitDecompress();

    return SDL_APP_CONTINUE;  /* carry on with the program! */
}
// BUG TODO : ARRUMAR PRA TROCAR DE VOLTA PRO MONITOR 1
void UpdateScreen() {
    IDXGIOutput* newOutput;
	HRESULT hr = idxgiAdapter->EnumOutputs(outputIndex, &newOutput);
    if (FAILED(hr)) {
        outputIndex--;
        return;
    }
    outdupldesc = {};
	
    dxgiOutputDuplication->Release();
    idxgiOutput1->Release();
    idxgiOutput->Release();
    stagingTexture->Release();

    idxgiOutput = newOutput;
    idxgiOutput->QueryInterface(&idxgiOutput1);
	hr = idxgiOutput1->DuplicateOutput(d3d11Device, &dxgiOutputDuplication);
    if (FAILED(hr)) {
        outputIndex--;
        UpdateScreen();
        return;
    }
	dxgiOutputDuplication->GetDesc(&outdupldesc);

	D3D11_TEXTURE2D_DESC text2dDesc = {};
	text2dDesc.Usage = D3D11_USAGE_STAGING;
	text2dDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	text2dDesc.BindFlags = 0;
	text2dDesc.Width = outdupldesc.ModeDesc.Width;
	text2dDesc.Height = outdupldesc.ModeDesc.Height;
	text2dDesc.Format = outdupldesc.ModeDesc.Format;
	text2dDesc.MipLevels = 1;
	text2dDesc.ArraySize = 1;
	text2dDesc.SampleDesc.Count = 1;
	text2dDesc.SampleDesc.Quality = 0;
	text2dDesc.MiscFlags = 0;
	d3d11Device->CreateTexture2D(&text2dDesc, nullptr, &stagingTexture);
	
	SDL_DestroyTexture(screenTexture);
	screenTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_BGRA32, SDL_TEXTUREACCESS_STREAMING, outdupldesc.ModeDesc.Width, outdupldesc.ModeDesc.Height);
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* event)
{

    ImGui_ImplSDL3_ProcessEvent(event);

    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS;  /* end the program, reporting success to the OS. */
    }
    
	return SDL_APP_CONTINUE;  /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void* appstate)
{
    ImGuiIO& io = ImGui::GetIO(); (void)io;

    const double now = ((double)SDL_GetTicks()) / 1000.0;  /* convert from milliseconds to seconds. */
    /* choose the color for the frame we will draw. The sine wave trick makes it fade between colors smoothly. */
    const float red = (float)(0.5 + 0.5 * SDL_sin(now));
    const float green = (float)(0.5 + 0.5 * SDL_sin(now + SDL_PI_D * 2 / 3));
    const float blue = (float)(0.5 + 0.5 * SDL_sin(now + SDL_PI_D * 4 / 3));
    SDL_SetRenderDrawColorFloat(renderer, red, green, blue, SDL_ALPHA_OPAQUE_FLOAT);  /* new color, full alpha. */

    // Start the Dear ImGui frame
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();



    // Tela principal do imgui
    ImGui::Begin("Concord Panel");
    ImGui::SeparatorText("Welcome to CONCORD!!!!");
    
    ImGui::InputInt("Porta", &porta);

    ImGui::SeparatorText("HOST");
	
    char textBuf[256];
	strncpy_s(textBuf, sizeof(textBuf), Host::hostIp.c_str(), _TRUNCATE);
    if (ImGui::InputText("Host Ip", textBuf, sizeof(textBuf))) {
        Host::hostIp = std::string(textBuf);
    }
	
	ImGui::InputInt("Quality", &quality);
	std::string downscaleText = "Downscale (" + std::to_string(outdupldesc.ModeDesc.Height/scale) + "p)";
	if (ImGui::InputInt(downscaleText.c_str(), &scale)) {
		if (scale <= 1) {
			scale = 2;
		}
	}
	if (ImGui::InputInt("Intervalo (ms)", &frameInterval)) {
		if (frameInterval <= 1) {
			frameInterval = 1;
		}
	}

	if (ImGui::InputInt("Screen index", &outputIndex)) {
		if (outputIndex < 0) {
			outputIndex = 0;
        }
        else {
    		UpdateScreen();
        }
	}

	ImGui::Checkbox("Transmitir Audio", &enableAudio);
	if (enableAudio) {
		if (ImGui::Button("Atualizar Lista")) {
			audioApps = AudioCapture::GetActiveAudioApps();
			selectedAudioAppIdx = -1;
		}

		const char* preview = (selectedAudioAppIdx >= 0 && selectedAudioAppIdx < (int)audioApps.size())
			? audioApps[selectedAudioAppIdx].name.c_str()
			: "Desktop";

		if (ImGui::BeginCombo("App", preview)) {
			if (ImGui::Selectable("Desktop", selectedAudioAppIdx == -1)) {
				selectedAudioAppIdx = -1;
			}
			for (int i = 0; i < (int)audioApps.size(); i++) {
				std::string label = audioApps[i].name + " (" + std::to_string(audioApps[i].pid) + ")";
				if (ImGui::Selectable(label.c_str(), selectedAudioAppIdx == i)) {
					selectedAudioAppIdx = i;
				}
			}
			ImGui::EndCombo();
		}

		if (selectedAudioAppIdx >= 0) {
			ImGui::Checkbox("Capturar apenas este app", &audioIncludeOnly);
		}
	}

    if (ImGui::Button("START TRANSMISSION")) {
        CD_HOST_TRACE("INICIALIZANDO TRANSMISSÃO...");
        Host::StartSocket();

		if (enableAudio) {
			uint32_t pid = (selectedAudioAppIdx >= 0 && selectedAudioAppIdx < (int)audioApps.size())
				? audioApps[selectedAudioAppIdx].pid
				: 0;
			bool modeInclude = (pid != 0) ? audioIncludeOnly : false;

			AudioCapture::Start(pid, modeInclude, [](const uint8_t* data, uint16_t size) {
				Host::SendAudioPackage(static_cast<unsigned short>(porta + 1), data, size);
				});
		}
    }
    if (Host::GetSocketOpen()) {
        //Host::SendPackage(27015); // host transmite nessa porta
        Uint64 nowMs = SDL_GetTicks();
        if (nowMs - lastSendTime >= (Uint64)frameInterval) {
            ID3D11Texture2D* desktopTexture;
            IDXGIResource* dxgiResource = nullptr;
            DXGI_OUTDUPL_FRAME_INFO frameInfo = {};
            HRESULT hr = dxgiOutputDuplication->AcquireNextFrame(0, &frameInfo, &dxgiResource);
            if (SUCCEEDED(hr)) {
                lastSendTime = nowMs;
    		    hr = dxgiResource->QueryInterface(&desktopTexture);
	            if (SUCCEEDED(hr)) {
	                deviceContext->CopyResource(stagingTexture, desktopTexture);
	                desktopTexture->Release();
	                dxgiResource->Release();
	                dxgiOutputDuplication->ReleaseFrame();
	                D3D11_MAPPED_SUBRESOURCE mappedResource = {};
	                hr = deviceContext->Map(stagingTexture, 0, D3D11_MAP_READ, 0, &mappedResource);
	                if (SUCCEEDED(hr)) {
	            	
	            	    const int dstW = outdupldesc.ModeDesc.Width / scale;
	            	    const int dstH = outdupldesc.ModeDesc.Height / scale;
	            	
	            	    static std::vector<uint32_t> downscaleBuf;
	            	    downscaleBuf.resize(static_cast<size_t>(dstW) * dstH);
	            	

	            	    const unsigned char* srcBytes = static_cast<const unsigned char*>(mappedResource.pData);
	            	    for (int y = 0; y < dstH; y++) {
	            		    const uint32_t* srcRow = reinterpret_cast<const uint32_t*>(srcBytes + (y * scale) * mappedResource.RowPitch);
	            		    uint32_t* dstRow = downscaleBuf.data() + y * dstW;
	            		    for (int x = 0; x < dstW; x++) {
	            			    dstRow[x] = srcRow[x * scale];
	            		    }
	            	    }
	            	
		                // usar mappedResource.pData aqui
                        SDL_UpdateTexture(screenTexture, nullptr, mappedResource.pData, mappedResource.RowPitch);

                        // Comprimir e mandar
                        unsigned char* jpegBuf = nullptr;
                        unsigned long jpegSize = 0;
                        int success = tjCompress2(TURBOHandle, reinterpret_cast<const unsigned char*>(downscaleBuf.data()), dstW, dstW * 4, dstH, TJPF_BGRA, &jpegBuf, &jpegSize, TJSAMP_420, quality, TJFLAG_FASTDCT);
                    
	            	    if (success == 0) {
	            		    // Enviar os dados aqui
	                        Host::SendPackage(porta, jpegBuf, jpegSize, dstW, dstH);
                            //CD_HOST_INFO("TAMANHO EM KB: " + std::to_string(jpegSize / 1024));
                        }else {
                            CD_HOST_ERROR("ERRO COM O JPEG: " + std::string(tjGetErrorStr()));
                        }

	            	    tjFree(jpegBuf);
	                }
        		    deviceContext->Unmap(stagingTexture, 0);
	            }
            }
        }


	    if (ImGui::Button("STOP TRANSMISSION")) {
			CD_HOST_TRACE("FINALIZANDO TRANSMISSÃO...");
            AudioCapture::Stop();
            Host::CloseSocket();
	    }
    }

    ImGui::SeparatorText("CLIENT");

    if (ImGui::Button("WATCH TRANSMISSION")) {
        CD_CLIENT_INFO("PEGANDO TRANSMISSÃO...");
        //Client::StartSocket(27016);
        Client::StartSocket(porta);
    }
    if (Client::GetSocketOpen()) {
    	if (Core::GetClientHasNewFrame()) {
    		if (Client::RecvData.width != screenTexture->w || Client::RecvData.height != screenTexture->h) {
    			SDL_DestroyTexture(screenTexture);
    			screenTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_BGRA32, SDL_TEXTUREACCESS_STREAMING, Client::RecvData.width, Client::RecvData.height);
    		}
    		SDL_UpdateTexture(screenTexture, nullptr, Client::pixelBuffer.data(), Client::RecvData.width * 4);
    		Core::SetClientHasNewFrame(false);
    	}

	    if (ImGui::Button("STOP WATCHING")) {
            Client::CloseSocket();
	    }
    }
	if (ImGui::SliderFloat("Volume", &clientVolume, 0.0f, 2.0f, "%.2fx")) {
		Client::SetVolume(clientVolume);
	}
	
	ImGui::SeparatorText("Info.");
	ImGui::Text("Frames Capturados: %d", Client::framesCapturados);
	ImGui::Text("Frames Perdidos: %d", Client::framesPerdidos);

    ImGui::End();

    ImGui::Render();
    SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);

    /* clear the window to the draw color. */
    SDL_RenderClear(renderer);
    if ((Host::GetSocketOpen() || Client::GetSocketOpen()) && screenTexture != nullptr) {
        SDL_RenderTexture(renderer, screenTexture, nullptr, nullptr);
    }
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
    /* put the newly-cleared rendering on the screen. */
    SDL_RenderPresent(renderer);

    return SDL_APP_CONTINUE;  /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void* appstate, SDL_AppResult result)
{
    ImGui::SaveIniSettingsToDisk(ImGui::GetIO().IniFilename);
    AudioCapture::Stop();
    Client::CloseSocket();
    Host::CloseSocket();
    /* SDL will clean up the window/renderer for us. */
}
