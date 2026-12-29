#pragma once

#include <SDL3/SDL.h>

struct GameConfig
{
    int width = 800;
    int height = 600;
    int framerate = 60;
};

class Engine
{
public:
    explicit Engine(const GameConfig& config);
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    bool initialize();
    int run();

private:
    void processEvents();
    void render();

    GameConfig config_;

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;

    bool running_ = false;
};
