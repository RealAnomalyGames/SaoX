#pragma once

#include <string>

namespace sao {

class Game {
public:
    Game(const std::string& name, int width, int height);

    int framerate = 60;

    void run();
    void exit();

    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

private:
    std::string title;
    int windowWidth;
    int windowHeight;

    bool running = false;

    void createWindow();
    void processEvents();
    void update();

    void* windowHandle = nullptr;
};

}
