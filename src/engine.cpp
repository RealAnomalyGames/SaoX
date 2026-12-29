#include "engine.hpp"

#include <iostream>

Engine::Engine(const GameConfig& config)
    : config_(config)
{
}

Engine::~Engine()
{
    if (renderer_)
    {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }

    if (window_)
    {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }

    SDL_Quit();
}

bool Engine::initialize()
{
    SDL_SetMainReady();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0)
    {
        std::cerr << "Sao-1X: SDL initialization failed: "
                  << SDL_GetError() << '\n';

        return false;
    }

    window_ = SDL_CreateWindow(
        "Sao-1X",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        config_.width,
        config_.height,
        SDL_WINDOW_SHOWN
    );

    if (!window_)
    {
        std::cerr << "Sao-1X: Window creation failed: "
                  << SDL_GetError() << '\n';

        return false;
    }

    renderer_ = SDL_CreateRenderer(
        window_,
        -1,
        SDL_RENDERER_ACCELERATED
    );

    if (!renderer_)
    {
        renderer_ = SDL_CreateRenderer(
            window_,
            -1,
            SDL_RENDERER_SOFTWARE
        );
    }

    if (!renderer_)
    {
        std::cerr << "Sao-1X: Renderer creation failed: "
                  << SDL_GetError() << '\n';

        return false;
    }

    SDL_SetRenderDrawBlendMode(
        renderer_,
        SDL_BLENDMODE_BLEND
    );

    running_ = true;

    std::cout << "Sao-1X initialized successfully.\n";
    std::cout << "Resolution: "
              << config_.width << "x"
              << config_.height << '\n';

    std::cout << "Target FPS: "
              << config_.framerate << '\n';

    return true;
}

void Engine::processEvents()
{
    SDL_Event event;

    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_QUIT)
        {
            running_ = false;
        }

        if (event.type == SDL_KEYDOWN &&
            event.key.keysym.sym == SDLK_ESCAPE)
        {
            running_ = false;
        }
    }
}

void Engine::render()
{
    // Temporary M1 background color.
    SDL_SetRenderDrawColor(
        renderer_,
        20,
        24,
        38,
        255
    );

    SDL_RenderClear(renderer_);

    SDL_RenderPresent(renderer_);
}

int Engine::run()
{
    const Uint64 frequency = SDL_GetPerformanceFrequency();

    const double targetFrameTime =
        1.0 / static_cast<double>(config_.framerate);

    while (running_)
    {
        const Uint64 frameStart = SDL_GetPerformanceCounter();

        processEvents();

        if (!running_)
        {
            break;
        }

        render();

        const Uint64 frameEnd = SDL_GetPerformanceCounter();

        const double elapsed =
            static_cast<double>(frameEnd - frameStart) /
            static_cast<double>(frequency);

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
