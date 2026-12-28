
#include "sao/SXLanguage.hpp"

#include <iostream>
#include <string>

static bool check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        return false;
    }

    return true;
}

int main() {
    Sao::SXLanguage language;

    const std::string source = R"(
        // Callback registration
        fnc onCreate("Player") {
            Sao.msg("Game started!");
        }

        fnc onDestroy("Player") {
            Sao.msg("Player destroyed!");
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

        fnc onNewScene("Level2") {
            Sao:ChangeScene("Level3");
        }
    )";

    if (!check(language.loadSource(source),
        "valid script loads")) {
        std::cerr << language.error() << '\n';
        return 1;
    }

    if (!check(language.callbacks().size() == 7,
        "seven callbacks registered")) {
        return 1;
    }

    bool messageReceived = false;
    bool sceneReceived = false;

    Sao::SXRuntimeHooks hooks;

    hooks.message = [&](const std::string& message) {
        messageReceived = message == "Game started!";
    };

    hooks.changeScene = [&](const std::string& scene) {
        sceneReceived = scene == "Level3";
    };

    language.setHooks(std::move(hooks));

    if (!check(language.invoke("onCreate", "Player"),
        "onCreate invocation")) {
        return 1;
    }

    if (!check(messageReceived,
        "Sao.msg callback execution")) {
        return 1;
    }

    if (!check(language.invoke("onNewScene", "Level2"),
        "onNewScene invocation")) {
        return 1;
    }

    if (!check(sceneReceived,
        "scene command execution")) {
        return 1;
    }

    const std::string invalid = R"(
        fnc onCreate("Player") {
            Invalid.command();
        }
    )";

    if (!check(!language.loadSource(invalid),
        "invalid command rejected")) {
        return 1;
    }

    if (!check(language.hasError(),
        "syntax error reported")) {
        return 1;
    }

    if (!check(
        language.error().find("Line") != std::string::npos,
        "error includes line number"
    )) {
        return 1;
    }

    const std::string missingBrace = R"(
        fnc onCreate("Player") {
            Sao.msg("Hello");
    )";

    if (!check(!language.loadSource(missingBrace),
        "missing closing brace rejected")) {
        return 1;
    }

    const std::string sleepScript = R"(
        fnc onCreate("Player") {
            Sao.msg("Before sleep");
            Sao.sleep(3);
            Sao.msg("After sleep");
        }
    )";

    if (!language.loadSource(sleepScript)) {
        std::cerr << language.error() << '\n';
        return 1;
    }

    int messages = 0;

    Sao::SXRuntimeHooks sleepHooks;

    sleepHooks.message = [&](const std::string&) {
        ++messages;
    };

    language.setHooks(std::move(sleepHooks));

    if (!language.invoke("onCreate", "Player")) {
        std::cerr << language.error() << '\n';
        return 1;
    }

    if (messages != 1) {
        std::cerr << "Sleep did not pause execution.\n";
        return 1;
    }

    language.update();
    language.update();

    if (messages != 1) {
        std::cerr << "Sleep resumed too early.\n";
        return 1;
    }

    language.update();

    if (messages != 2) {
        std::cerr << "Sleep did not resume after three frames.\n";
        return 1;
    }

    std::cout << "All SXLanguage tests passed.\n";
    return 0;
}
