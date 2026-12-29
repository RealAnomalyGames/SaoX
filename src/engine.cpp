#include "engine.hpp"
#include "lua_runtime.hpp"

#include <algorithm>
#include <iostream>

Engine::Engine(const GameConfig& config)
    : config_(config)
{
}

Engine::~Engine()
{
    if (renderer_)
        SDL_DestroyRenderer(renderer_);

    if (window_)
        SDL_DestroyWindow(window_);

    SDL_Quit();
}

bool Engine::initialize()
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
    {
        std::cerr
            << "Sao-1X: SDL3 initialization failed: "
            << SDL_GetError()
            << '\n';

        return false;
    }

    window_ = SDL_CreateWindow(
        "Sao-1X",
        config_.width,
        config_.height,
        0
    );

    if (!window_)
    {
        std::cerr
            << "Sao-1X: Window creation failed: "
            << SDL_GetError()
            << '\n';

        return false;
    }

    SDL_SetWindowPosition(
        window_,
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED
    );

    renderer_ = SDL_CreateRenderer(
        window_,
        nullptr
    );

    if (!renderer_)
    {
        std::cerr
            << "Sao-1X: Renderer creation failed: "
            << SDL_GetError()
            << '\n';

        return false;
    }

    SDL_SetRenderDrawBlendMode(
        renderer_,
        SDL_BLENDMODE_BLEND
    );

    running_ = true;

    std::cout << "Sao-1X initialized successfully.\n";
    std::cout << "SDL3 initialized successfully.\n";

    return true;
}

void Engine::setWidth(int width)
{
    config_.width = width;

    if (window_)
    {
        SDL_SetWindowSize(
            window_,
            config_.width,
            config_.height
        );
    }
}

void Engine::setHeight(int height)
{
    config_.height = height;

    if (window_)
    {
        SDL_SetWindowSize(
            window_,
            config_.width,
            config_.height
        );
    }
}

void Engine::setFramerate(int framerate)
{
    config_.framerate = std::max(1, framerate);
}

SDL_Renderer* Engine::renderer() const
{
    return renderer_;
}

bool Engine::keyDown(SDL_Scancode key) const
{
    const bool* keys = SDL_GetKeyboardState(nullptr);

    return keys && keys[key];
}

bool Engine::mouseDown(Uint8 button) const
{
    return (
        SDL_GetMouseState(nullptr, nullptr) &
        SDL_BUTTON_MASK(button)
    ) != 0;
}

void Engine::mousePosition(float& x, float& y) const
{
    SDL_GetMouseState(&x, &y);
}

void Engine::processEvents()
{
    SDL_Event event;

    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_QUIT)
            running_ = false;

        if (event.type == SDL_EVENT_KEY_DOWN &&
            event.key.key == SDLK_ESCAPE)
        {
            running_ = false;
        }
    }
}

void Engine::render(LuaRuntime& runtime)
{
    SDL_SetRenderDrawColor(
        renderer_,
        20,
        24,
        38,
        255
    );

    SDL_RenderClear(renderer_);

    runtime.update();

    runtime.render(
        renderer_,
        config_.width,
        config_.height
    );

    SDL_RenderPresent(renderer_);
}

int Engine::run(LuaRuntime& runtime)
{
    while (running_ && runtime.isRunning())
    {
        const Uint64 frameStart =
            SDL_GetPerformanceCounter();

        processEvents();

        if (!running_)
            break;

        render(runtime);

        const Uint64 frameEnd =
            SDL_GetPerformanceCounter();

        const Uint64 frequency =
            SDL_GetPerformanceFrequency();

        const double elapsed =
            static_cast<double>(frameEnd - frameStart) /
            static_cast<double>(frequency);

        const double targetFrameTime =
            1.0 / static_cast<double>(
                std::max(1, config_.framerate)
            );

        const double remaining =
            targetFrameTime - elapsed;

        if (remaining > 0.001)
        {
            SDL_Delay(
                static_cast<Uint32>(remaining * 1000.0)
            );
        }
    }

    return 0;
}
