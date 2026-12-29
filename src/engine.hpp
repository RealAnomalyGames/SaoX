#pragma once

#include <SDL3/SDL.h>

struct GameConfig
{
    int width = 800;
    int height = 600;
    int framerate = 60;
};

class LuaRuntime;

class Engine
{
public:
    explicit Engine(const GameConfig& config);
    ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    bool initialize();
    int run(LuaRuntime& runtime);

    void setWidth(int width);
    void setHeight(int height);
    void setFramerate(int framerate);

    SDL_Renderer* renderer() const;

    bool keyDown(SDL_Scancode key) const;
    bool mouseDown(Uint8 button) const;

    void mousePosition(float& x, float& y) const;

private:
    void processEvents();
    void render(LuaRuntime& runtime);

    GameConfig config_;

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;

    bool running_ = false;
};
