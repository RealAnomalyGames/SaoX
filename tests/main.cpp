
#include "sao/SXLanguage.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

static int failures = 0;

static void check(bool condition, const std::string& name) {
    if (condition) {
        std::cout << "[PASS] " << name << '\n';
    }
    else {
        std::cerr << "[FAIL] " << name << '\n';
        ++failures;
    }
}

int main() {
    using namespace Sao;

    SXLanguage language;

    // --------------------------------------------------------
    // Parser coverage
    // --------------------------------------------------------

    const std::string parserScript = R"(
        fnc onCreate("Player") {
            Sao.msg("Created");
            Sao.sleep(1);
            Sao:CreateObj("Enemy", "./assets/sprites/enemy.png", 10, 20);
            Sao:DestroyObj(self);
            Sao:setBckgrnd("./assets/backgrounds/level.png");
            sound.Play("./assets/sounds/hit.wav");
            object:SetMovement(RIGHT, 5);
            object.horizMovement = 3;
            object.vertMovement = 4;
            object.position = Vec2(10, 20);
            object.position += Vec2(5, 5);
            object.position = Vec2Random;
            Sao:ChangeScene("Level2");
            Sao:Exit;
        }

        fnc onDestroy("Player") {
            Sao.msg("Destroyed");
        }

        fnc onUpdate("Player") {
            object.horizMovement = 2;
        }

        fnc onMouseDown("Player", mouseButtonInt) {
            Sao.msg("Mouse");
        }

        fnc onKeyDown("Player", keycode.SPACE) {
            Sao.msg("Key");
        }

        fnc onCollision("Player", collidedObject) {
            Sao.msg("Collision");
        }

        fnc onNewScene("Level2") {
            Sao.msg("New scene");
        }
    )";

    check(language.loadSource(parserScript), "Parse all M2 syntax");

    if (!language.hasError()) {
        check(language.callbacks().size() == 7,
            "Register all seven callback types");
    }

    // --------------------------------------------------------
    // Message execution
    // --------------------------------------------------------

    std::vector<std::string> messages;

    SXRuntimeHooks hooks;

    hooks.message = [&](const std::string& message) {
        messages.push_back(message);
    };

    hooks.clearMessage = [&]() {
        messages.push_back("<CLEAR>");
    };

    hooks.changeScene = [&](const std::string& scene) {
        messages.push_back("<SCENE:" + scene + ">");
    };

    hooks.exit = [&]() {
        messages.push_back("<EXIT>");
    };

    hooks.engineCommand = [](
        const SXCommand&,
        std::string&
    ) {
        return true;
    };

    language.setHooks(std::move(hooks));

    check(language.invoke("onDestroy", "Player"),
        "Invoke onDestroy callback");

    check(
        !messages.empty() && messages.back() == "Destroyed",
        "Execute Sao.msg"
    );

    // --------------------------------------------------------
    // Sleep scheduler
    // --------------------------------------------------------

    const std::string sleepScript = R"(
        fnc onCreate("SleepTest") {
            Sao.msg("Before");
            Sao.sleep(3);
            Sao.msg("After");
        }
    )";

    check(language.loadSource(sleepScript), "Parse sleep test");

    messages.clear();

    SXRuntimeHooks sleepHooks;

    sleepHooks.message = [&](const std::string& message) {
        messages.push_back(message);
    };

    language.setHooks(std::move(sleepHooks));

    check(language.invoke("onCreate", "SleepTest"),
        "Start sleep callback");

    check(messages.size() == 1 && messages[0] == "Before",
        "Execute before sleep immediately");

    language.update();
    check(messages.size() == 1, "Sleep frame 1");

    language.update();
    check(messages.size() == 1, "Sleep frame 2");

    language.update();
    check(
        messages.size() == 2 && messages[1] == "After",
        "Resume on third frame"
    );

    check(language.activeCallbackCount() == 0,
        "Finish callback after sleep");

    // --------------------------------------------------------
    // Zero-frame sleep
    // --------------------------------------------------------

    const std::string zeroSleepScript = R"(
        fnc onCreate("ZeroSleep") {
            Sao.msg("First");
            Sao.sleep(0);
            Sao.msg("Second");
        }
    )";

    check(language.loadSource(zeroSleepScript),
        "Parse zero sleep");

    messages.clear();
    language.setHooks(sleepHooks);

    check(language.invoke("onCreate", "ZeroSleep"),
        "Invoke zero sleep callback");

    check(
        messages.size() == 2 &&
        messages[0] == "First" &&
        messages[1] == "Second",
        "Zero sleep continues immediately"
    );

    // --------------------------------------------------------
    // Concurrent callbacks
    // --------------------------------------------------------

    const std::string concurrentScript = R"(
        fnc onUpdate("A") {
            Sao.msg("A1");
            Sao.sleep(2);
            Sao.msg("A2");
        }

        fnc onUpdate("B") {
            Sao.msg("B1");
            Sao.sleep(1);
            Sao.msg("B2");
        }
    )";

    check(language.loadSource(concurrentScript),
        "Parse concurrent callback script");

    messages.clear();
    language.setHooks(sleepHooks);

    language.invoke("onUpdate", "A");
    language.invoke("onUpdate", "B");

    check(messages.size() == 2,
        "Both callbacks start independently");

    language.update();

    check(messages.size() == 3 && messages.back() == "B2",
        "Shorter sleep resumes first");

    language.update();

    check(messages.size() == 4 && messages.back() == "A2",
        "Longer sleep resumes independently");

    check(language.activeCallbackCount() == 0,
        "Both callbacks finish");

    // --------------------------------------------------------
    // Scene change clears message
    // --------------------------------------------------------

    const std::string sceneScript = R"(
        fnc onCreate("SceneTest") {
            Sao.msg("Old message");
            Sao:ChangeScene("Next");
        }
    )";

    check(language.loadSource(sceneScript),
        "Parse scene change");

    messages.clear();

    SXRuntimeHooks sceneHooks;

    sceneHooks.message = [&](const std::string& value) {
        messages.push_back(value);
    };

    sceneHooks.clearMessage = [&]() {
        messages.push_back("<CLEAR>");
    };

    sceneHooks.changeScene = [&](const std::string& value) {
        messages.push_back("<SCENE:" + value + ">");
    };

    language.setHooks(std::move(sceneHooks));

    language.invoke("onCreate", "SceneTest");

    check(
        messages.size() == 3 &&
        messages[0] == "Old message" &&
        messages[1] == "<CLEAR>" &&
        messages[2] == "<SCENE:Next>",
        "Scene change clears message and dispatches scene request"
    );

    // --------------------------------------------------------
    // Engine command dispatch
    // --------------------------------------------------------

    const std::string commandScript = R"(
        fnc onCreate("CommandTest") {
            Sao:CreateObj("Enemy", "./enemy.png", 10, 20);
            object.position = Vec2Random;
            sound.Play("./sound.wav");
        }
    )";

    check(language.loadSource(commandScript),
        "Parse engine command script");

    int dispatchedCommands = 0;

    SXRuntimeHooks commandHooks;

    commandHooks.engineCommand = [&](
        const SXCommand& command,
        std::string&
    ) {
        ++dispatchedCommands;
        return true;
    };

    language.setHooks(std::move(commandHooks));

    check(language.invoke("onCreate", "CommandTest"),
        "Dispatch engine commands");

    check(dispatchedCommands == 3,
        "All engine commands reach engine handler");

    // --------------------------------------------------------
    // Error reporting
    // --------------------------------------------------------

    check(!language.loadSource(R"(
        fnc onCreate("Bad") {
            Sao.sleep(-1);
        }
    )"), "Reject negative sleep");

    check(language.hasError(), "Report parser errors");

    check(!language.loadSource(R"(
        fnc onCreate("Bad") {
            Sao.sleep(1.5);
        }
    )"), "Reject decimal sleep duration");

    check(!language.loadSource(R"(
        fnc onCreate("Bad") {
            Unknown.Command();
        }
    )"), "Reject unknown command");

    check(!language.loadSource(R"(
        fnc unknownCallback("Bad") {
            Sao.msg("Invalid");
        }
    )"), "Reject unknown callback");

    check(!language.loadSource(R"(
        fnc onCreate("Bad") {
            Sao.msg("Unclosed);
        }
    )"), "Reject unterminated string");

    // --------------------------------------------------------

    if (failures != 0) {
        std::cerr << "\n" << failures << " test(s) failed.\n";
        return EXIT_FAILURE;
    }

    std::cout << "\nAll M2 tests passed.\n";
    return EXIT_SUCCESS;
}
