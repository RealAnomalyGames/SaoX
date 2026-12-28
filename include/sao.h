#pragma once

#include <string>

namespace sao {

class Game {
public:
    Game(const std::string& title, int width, int height);
    ~Game();

    int framerate = 60;

    void run();
    void exit();

    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

private:
    std::string title_;
    int width_;
    int height_;

    bool running_ = false;
    void* window_ = nullptr;

    bool createWindow();
    void processEvents();
    void update();
    void render();
};

}
