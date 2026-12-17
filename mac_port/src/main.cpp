#include "game_screens.h"
#include "renderer.h"
#include <SDL.h>
#include <cstdlib>
#include <ctime>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

struct AppLoopState {
    JRenderer* renderer = nullptr;
    XApplication* app = nullptr;
    uint32_t lastTickTime = 0;
    bool running = true;
};

static AppLoopState* g_loopState = nullptr;

#ifdef __EMSCRIPTEN__
extern "C" {
EMSCRIPTEN_KEEPALIVE void HopmonTogglePause() {
    if (g_loopState && g_loopState->app) {
        g_loopState->app->TogglePause();
    }
}

EMSCRIPTEN_KEEPALIVE void HopmonVirtualKey(int scancode, int down) {
    if (g_loopState && g_loopState->app && g_loopState->app->DInput()) {
        g_loopState->app->DInput()->OnKeyEvent((SDL_Scancode)scancode, down != 0);
    }
}

EMSCRIPTEN_KEEPALIVE void HopmonReturnToTitle() {
    if (g_loopState && g_loopState->app) {
        if (g_loopState->app->IsPaused()) g_loopState->app->TogglePause();
        g_loopState->app->ClearQuitAndReturnToTitle();
    }
}
}
#endif

static void RunOneIteration(void* userdata) {
    auto* state = static_cast<AppLoopState*>(userdata);
    if (!state || !state->running) return;

    JRenderer& renderer = *state->renderer;
    XApplication& app = *state->app;

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            state->running = false;
        } else if (ev.type == SDL_WINDOWEVENT) {
            if (ev.window.event == SDL_WINDOWEVENT_RESIZED ||
                ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                int dw = 0, dh = 0;
                SDL_GL_GetDrawableSize(renderer.Window(), &dw, &dh);
                renderer.OnResize(dw, dh);
            } else if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                app.DInput()->ClearKeys();
            }
        } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
            if (ev.key.keysym.scancode == SDL_SCANCODE_P) {
                app.TogglePause();
            } else if (ev.key.keysym.scancode == SDL_SCANCODE_F11 ||
                       (ev.key.keysym.scancode == SDL_SCANCODE_RETURN && (ev.key.keysym.mod & KMOD_ALT)) ||
                       (ev.key.keysym.scancode == SDL_SCANCODE_F && (ev.key.keysym.mod & KMOD_GUI))) {
                renderer.ToggleFullscreen();
            } else {
                app.DInput()->OnKeyEvent(ev.key.keysym.scancode, true);
            }
        } else if (ev.type == SDL_KEYUP) {
            app.DInput()->OnKeyEvent(ev.key.keysym.scancode, false);
        } else if (ev.type == SDL_CONTROLLERDEVICEADDED || ev.type == SDL_CONTROLLERDEVICEREMOVED) {
            app.DInput()->OnControllerEvent();
        }
    }

    uint32_t now = SDL_GetTicks();
    if (now < state->lastTickTime) state->lastTickTime = now;
    uint32_t dt = now - state->lastTickTime;
    if (dt >= 10) {
        uint32_t frameCount = dt / 10;
        state->lastTickTime = now - (dt % 10);
        app.FrameMove(frameCount);
        app.Render();
    } else {
#ifndef __EMSCRIPTEN__
        SDL_Delay(1);
#endif
    }

    if (app.ShouldQuit()) {
#ifdef __EMSCRIPTEN__
        app.ClearQuitAndReturnToTitle();
#else
        state->running = false;
#endif
    }
}

int main(int /*argc*/, char* /*argv*/[]) {
    std::srand((unsigned int)std::time(nullptr));

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Hopmon", SDL_GetError(), nullptr);
        return 1;
    }

    JRenderer renderer;
#ifdef __EMSCRIPTEN__
    if (!renderer.Init("Hopmon", 640, 480)) {
#else
    if (!renderer.Init("Hopmon", 800, 600)) {
#endif
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Hopmon", "Failed to create OpenGL window.", nullptr);
        SDL_Quit();
        return 1;
    }

    XApplication app;
    if (!app.Create()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Hopmon", "Failed to initialize Hopmon.", renderer.Window());
        renderer.Shutdown();
        SDL_Quit();
        return 1;
    }

    AppLoopState state;
    state.renderer = &renderer;
    state.app = &app;
    state.lastTickTime = SDL_GetTicks();
    state.running = true;
    g_loopState = &state;

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(RunOneIteration, &state, 0, 1);
#else
    while (state.running) {
        RunOneIteration(&state);
    }
    renderer.Shutdown();
    SDL_Quit();
#endif
    return 0;
}
