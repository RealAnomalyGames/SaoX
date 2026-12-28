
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

    scriptRuntime.setMessageHandler(
        [this](const std::string& message) {
            gameWindow.setMessage(message);
        }
    );

    scriptRuntime.setSceneHandler(
        [this](const std::string&) {
            gameWindow.clearMessage();
        }
    );

    scriptRuntime.setExitHandler(
        [this]() {
            gameWindow.close();
        }
    );

    scriptRuntime.setCommandHandler(
        [](const SXCommand& command) {
            std::cerr
                << "SXLanguage command reserved for a later engine subsystem: "
                << command.source
                << '\n';
        }
    );

    const auto scriptPath = projectPath / "main.sxl";

    if (!scriptRuntime.loadFile(scriptPath)) {
        std::cerr << "SXLanguage error: "
                  << scriptRuntime.error()
                  << '\n';

        gameWindow.close();
        return false;
    }

    initialized = true;

    std::cout << "Sao-1X initialized successfully.\n";
    std::cout << "Game: " << properties.gameName << '\n';
    std::cout << "SXLanguage callbacks: "
              << scriptRuntime.callbacks().size()
              << '\n';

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

SXLanguage& Engine::language() {
    return scriptRuntime;
}

}
