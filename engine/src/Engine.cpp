
#include "sao/Engine.hpp"

#include <iostream>
#include <thread>
#include <chrono>

namespace Sao {

bool Engine::initialize(
    const std::filesystem::path& projectPath
) {
    if (initialized) {
        return false;
    }

    std::cout << "Initializing Sao-1X...\n";

    if (!currentProject.load(projectPath)) {
        std::cerr << "Project error: "
                  << currentProject.error()
                  << '\n';

        return false;
    }

    const auto& properties = currentProject.properties();

    if (!gameWindow.create(
        properties.gameName,
        properties.windowWidth,
        properties.windowHeight,
        properties.isFullscreen
    )) {
        std::cerr << "Failed to create game window.\n";
        return false;
    }

    initialized = true;

    std::cout << "Sao-1X initialized successfully.\n";
    std::cout << "Game: " << properties.gameName << '\n';

    return true;
}

void Engine::run() {
    if (!initialized) {
        return;
    }

    while (gameWindow.isOpen()) {
        gameWindow.processMessages();

        std::this_thread::sleep_for(
            std::chrono::milliseconds(1)
        );
    }
}

void Engine::shutdown() {
    if (!initialized) {
        return;
    }

    gameWindow.close();

    initialized = false;

    std::cout << "Sao-1X shut down.\n";
}

Project& Engine::project() {
    return currentProject;
}

Window& Engine::window() {
    return gameWindow;
}

}
