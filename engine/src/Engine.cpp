#include "sao/Engine.hpp"

#include <chrono>
#include <iostream>
#include <thread>
#include <utility>

namespace Sao {

bool Engine::initialize(const std::filesystem::path& projectPath) {
    if (initialized) {
        return false;
    }

    std::cout << "Initializing Sao-1X...\n";

    if (!currentProject.load(projectPath)) {
        std::cerr << "Project error: "
                  << currentProject.error() << '\n';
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
    
    started = false;
    SXRuntimeHooks hooks;

    hooks.message = [this](const std::string& message) {
        gameWindow.setMessage(message);
    };

    hooks.clearMessage = [this]() {
        gameWindow.clearMessage();
    };

    hooks.changeScene = [this](const std::string& sceneName) {
        std::cout << "Scene change requested: " << sceneName << '\n';
    };

    hooks.exit = [this]() {
        gameWindow.close();
    };

    hooks.engineCommand = [](
        const SXCommand& command,
        std::string& errorMessage
    ) -> bool {
        errorMessage =
            "Command requires an engine subsystem: " +
            std::to_string(static_cast<int>(command.type));

        return false;
    };

    scriptRuntime.setHooks(std::move(hooks));

    if (!scriptRuntime.loadFile(projectPath / "main.sxl")) {
        std::cerr << "SXLanguage error: "
                  << scriptRuntime.error() << '\n';

        gameWindow.close();
        return false;
    }

    initialized = true;

    std::cout << "Sao-1X initialized successfully.\n";
    std::cout << "Game: " << properties.gameName << '\n';
    std::cout << "Registered callbacks: "
              << scriptRuntime.callbacks().size() << '\n';

    return true;
}

void Engine::run() {
    if (!initialized || started) {
        return;
    }

    started = true;

    // Execute the global startup callback exactly once.
    if (!scriptRuntime.invoke("onStart", "")) {
        std::cerr << "SXLanguage startup error: "
                  << scriptRuntime.error() << '\n';

        gameWindow.close();
        return;
    }

    while (gameWindow.isOpen()) {
        gameWindow.processMessages();

        if (!gameWindow.isOpen()) {
            break;
        }

        scriptRuntime.update();

        if (scriptRuntime.hasError()) {
            std::cerr << "SXLanguage runtime error: "
                      << scriptRuntime.error() << '\n';

            gameWindow.close();
            break;
        }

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
