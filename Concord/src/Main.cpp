#define SDL_MAIN_USE_CALLBACKS 1  /* use the callbacks instead of main() */

#include <iostream>

#include <WinSock2.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include "Core/Core.h"
#include "Host/Host.h"
#include "Client/Client.h"

#include "Utils/Log.h"

/* We will use this renderer to draw into this window every frame. */
static SDL_Window* window = NULL;
static SDL_Renderer* renderer = NULL;

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[])
{
    // Teste do log
    Concord::Log::Init();
    CD_CORE_INFO("CONCORD INITIALIZED");
    // Teste do host client e core na inicizliacao:
    CD_HOST_ERROR("HOST TEST...");
	Host::HostFunction();
    CD_CLIENT_WARN("CLIENT TEST...");
    Client::ClientFunction();
    CD_CORE_TRACE("CORE TEST...");
    Core::CoreFunction();

    SDL_SetAppMetadata("Example Renderer Clear", "1.0", "com.example.renderer-clear");

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    float main_scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    SDL_WindowFlags window_flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY;

    if (!SDL_CreateWindowAndRenderer("Concord Application", (int)(1280 * main_scale), (int)(720 * main_scale), window_flags, &window, &renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    SDL_SetRenderVSync(renderer, 0);

    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_ShowWindow(window);

    //SDL_SetRenderLogicalPresentation(renderer, 640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    // setup imgui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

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

    return SDL_APP_CONTINUE;  /* carry on with the program! */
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
    ImGui::SeparatorText("HOST");
    if (ImGui::Button("START TRANSMISSION")) {
        CD_HOST_TRACE("INICIALIZANDO TRANSMISSÃO...");
        Host::StartSocket();
    }
    if (Host::GetSocketOpen()) {
	    if (ImGui::Button("STOP TRANSMISSION")) {
			CD_HOST_TRACE("FINALIZANDO TRANSMISSÃO...");
            Host::CloseSocket();
	    }
    }

    ImGui::SeparatorText("CLIENT");
    
	// Texto Editável pra colocar o ip do host / transmissor
    char ipBuffer[256];
    strncpy_s(ipBuffer, sizeof(ipBuffer), Client::GetHostAddress().c_str(), _TRUNCATE);

    if (ImGui::InputText("IP Address", ipBuffer, sizeof(ipBuffer))) {
        /// TODO / BUG Verificar se o ip é válido antes de setar (aí ele só reseta)
        Client::SetHostAddress(std::string(ipBuffer));
    }
    if (ImGui::Button("WATCH TRANSMISSION")) {
        CD_CLIENT_INFO("PEGANDO TRANSMISSÃO...");
        Client::StartSocket();
    }
    if (Client::GetSocketOpen()) {
        Client::TryGetPackage();
	    if (ImGui::Button("STOP WATCHING")) {
            Client::CloseSocket();
	    }
    }

    ImGui::End();

    ImGui::Render();
    SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);

    /* clear the window to the draw color. */
    SDL_RenderClear(renderer);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
    /* put the newly-cleared rendering on the screen. */
    SDL_RenderPresent(renderer);

    return SDL_APP_CONTINUE;  /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void* appstate, SDL_AppResult result)
{
    /* SDL will clean up the window/renderer for us. */
}
