#include "sao/SXLanguage.hpp"

#include <iostream>
#include <string>

int main() {
    Sao::SXLanguage language;

    const std::string validScript = R"(
        // Sao-1X SXLanguage test

        fnc onCreate("Player") {
            Sao.msg("Game started!");
        }

        fnc onUpdate("Player") {
            object.horizMovement = 5;
        }

        fnc onMouseDown("Player", mouseButtonInt) {
            Sao.msg("Mouse clicked!");
        }

        fnc onKeyDown("Player", keycode) {
            Sao.msg("Key pressed!");
        }

        fnc onCollision("Player", collidedObject) {
            Sao.msg("Collision!");
        }

        fnc onDestroy("Player") {
            Sao.msg("Player destroyed.");
        }

        fnc onNewScene("Level2") {
            Sao.msg("Welcome to Level 2!");
        }
    )";

    if (!language.loadSource(validScript)) {
        std::cerr << language.error() << '\n';
        return 1;
    }

    if (language.callbacks().size() != 7) {
        std::cerr << "Callback registration test failed.\n";
        return 1;
    }

    bool messageReceived = false;
    bool sceneReceived = false;
    bool exitReceived = false;

    language.setMessageHandler(
        [&](const std::string& message) {
            if (message == "Game started!") {
                messageReceived = true;
            }
        }
    );

    language.setSceneHandler(
        [&](const std::string&) {
            sceneReceived = true;
        }
    );

    language.setExitHandler(
        [&]() {
            exitReceived = true;
        }
    );

    if (!language.invoke("onCreate", "Player")) {
        std::cerr << language.error() << '\n';
        return 1;
    }

    if (!messageReceived) {
        std::cerr << "Message handler test failed.\n";
        return 1;
    }

    const std::string sceneScript = R"(
        fnc onNewScene("Level2") {
            Sao:ChangeScene("Level3");
        }
    )";

    if (!language.loadSource(sceneScript)) {
        std::cerr << language.error() << '\n';
        return 1;
    }

    if (!language.invoke("onNewScene", "Level2")) {
        std::cerr << language.error() << '\n';
        return 1;
    }

    if (!sceneReceived) {
        std::cerr << "Scene handler test failed.\n";
        return 1;
    }

    const std::string exitScript = R"(
        fnc onCreate("Player") {
            Sao:Exit;
        }
    )";

    if (!language.loadSource(exitScript)) {
        std::cerr << language.error() << '\n';
        return 1;
    }

    if (!language.invoke("onCreate", "Player")) {
        std::cerr << language.error() << '\n';
        return 1;
    }

    if (!exitReceived) {
        std::cerr << "Exit handler test failed.\n";
        return 1;
    }

    const std::string invalidScript = R"(
        fnc onCreate("Player") {
            Invalid.command();
        }
    )";

    if (language.loadSource(invalidScript)) {
        std::cerr << "Invalid command was accepted.\n";
        return 1;
    }

    if (!language.hasError()) {
        std::cerr << "Error reporting test failed.\n";
        return 1;
    }

    std::cout << "All SXLanguage tests passed.\n";

    return 0;
}
