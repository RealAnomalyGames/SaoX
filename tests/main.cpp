#include "sao/SXLanguage.hpp"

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
    // Global startup callback
    // --------------------------------------------------------

    check(language.loadSource(R"(
        fnc onStart() {
            Sao.msg("Game started!");
        }

        fnc onCreate("Player") {
            Sao.msg("Player created!");
        }
    )"), "Parse onStart callback");

    check(
        language.callbacks().size() == 2 &&
        language.callbacks()[0].name == "onStart" &&
        language.callbacks()[0].target.empty(),
        "Register global onStart callback"
    );

    std::vector<std::string> startupMessages;

    SXRuntimeHooks startupHooks;

    startupHooks.message = [&](const std::string& message) {
        startupMessages.push_back(message);
    };

    language.setHooks(startupHooks);

    check(
        language.invoke("onStart", ""),
        "Invoke global onStart callback"
    );

    check(
        startupMessages.size() == 1 &&
        startupMessages[0] == "Game started!",
        "Execute onStart commands"
    );

    check(
        language.invoke("onCreate", "Player"),
        "Invoke regular object callback after startup"
    );

    check(
        startupMessages.size() == 2 &&
        startupMessages[1] == "Player created!",
        "Execute object callback independently"
    );

    check(
        !language.loadSource(R"(
            fnc onStart("Player") {
                Sao.msg("Invalid");
            }
        )"),
        "Reject arguments on onStart"
    );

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

    check(language.loadSource(parserScript), "Parse all supported syntax");

    check(language.callbacks().size() == 7,
          "Register all seven callback types");

    std::vector<std::string> messages;

    SXRuntimeHooks hooks;

    hooks.message = [&](const std::string& value) {
        messages.push_back(value);
    };

    hooks.clearMessage = [&]() {
        messages.push_back("<CLEAR>");
    };

    hooks.changeScene = [&](const std::string& value) {
        messages.push_back("<SCENE:" + value + ">");
    };

    hooks.exit = [&]() {
        messages.push_back("<EXIT>");
    };

    hooks.engineCommand = [](const SXCommand&, std::string&) {
        return true;
    };

    language.setHooks(hooks);

    check(language.invoke("onDestroy", "Player"),
          "Invoke onDestroy");

    check(messages.size() == 1 && messages.back() == "Destroyed",
          "Execute message command");

    // Sleep scheduler.
    const std::string sleepScript = R"(
        fnc onCreate("SleepTest") {
            Sao.msg("Before");
            Sao.sleep(3);
            Sao.msg("After");
        }
    )";

    check(language.loadSource(sleepScript), "Parse sleep script");

    messages.clear();
    language.setHooks(hooks);

    check(language.invoke("onCreate", "SleepTest"),
          "Invoke sleeping callback");

    check(messages.size() == 1 && messages[0] == "Before",
          "Execute commands before sleep immediately");

    language.update();
    check(messages.size() == 1, "Sleep frame one");

    language.update();
    check(messages.size() == 1, "Sleep frame two");

    language.update();
    check(messages.size() == 2 && messages[1] == "After",
          "Resume after three frames");

    check(language.activeCallbackCount() == 0,
          "Remove completed callback");

    // Zero-frame sleep.
    const std::string zeroSleepScript = R"(
        fnc onCreate("ZeroSleep") {
            Sao.msg("First");
            Sao.sleep(0);
            Sao.msg("Second");
        }
    )";

    check(language.loadSource(zeroSleepScript), "Parse zero sleep");

    messages.clear();
    language.setHooks(hooks);

    check(language.invoke("onCreate", "ZeroSleep"),
          "Invoke zero sleep");

    check(messages.size() == 2 &&
          messages[0] == "First" &&
          messages[1] == "Second",
          "Zero sleep continues immediately");

    // Concurrent callbacks.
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
          "Parse concurrent callbacks");

    messages.clear();
    language.setHooks(hooks);

    check(language.invoke("onUpdate", "A"), "Start callback A");
    check(language.invoke("onUpdate", "B"), "Start callback B");

    check(messages.size() == 2,
          "Both callbacks start independently");

    language.update();

    check(messages.size() == 3 && messages.back() == "B2",
          "Shorter sleep resumes first");

    language.update();

    check(messages.size() == 4 && messages.back() == "A2",
          "Longer sleep resumes independently");

    check(language.activeCallbackCount() == 0,
          "Concurrent callbacks finish");

    // Scene change.
    const std::string sceneScript = R"(
        fnc onCreate("SceneTest") {
            Sao.msg("Old message");
            Sao:ChangeScene("Next");
            Sao.msg("Must not execute");
        }
    )";

    check(language.loadSource(sceneScript), "Parse scene change");

    messages.clear();
    language.setHooks(hooks);

    check(language.invoke("onCreate", "SceneTest"),
          "Invoke scene change");

    check(messages.size() == 3 &&
          messages[0] == "Old message" &&
          messages[1] == "<CLEAR>" &&
          messages[2] == "<SCENE:Next>",
          "Scene change clears message and stops current callback");

    // Exit stops callback.
    const std::string exitScript = R"(
        fnc onCreate("ExitTest") {
            Sao.msg("Before exit");
            Sao:Exit;
            Sao.msg("Must not execute");
        }
    )";

    check(language.loadSource(exitScript), "Parse exit command");

    messages.clear();

    bool exitCalled = false;

    SXRuntimeHooks exitHooks;

    exitHooks.message = [&](const std::string& value) {
        messages.push_back(value);
    };

    exitHooks.exit = [&]() {
        exitCalled = true;
        messages.push_back("<EXIT>");
    };

    language.setHooks(exitHooks);

    check(language.invoke("onCreate", "ExitTest"),
          "Invoke exit callback");

    check(exitCalled, "Exit hook is called");

    check(
        messages.size() == 2 &&
        messages[0] == "Before exit" &&
        messages[1] == "<EXIT>",
        "Exit stops callback execution"
    );

    // Engine command dispatch.
    const std::string commandScript = R"(
        fnc onCreate("CommandTest") {
            Sao:CreateObj("Enemy", "./enemy.png", 10, 20);
            object.position = Vec2Random;
            sound.Play("./sound.wav");
        }
    )";

    check(language.loadSource(commandScript), "Parse engine commands");

    int dispatchedCommands = 0;

    SXRuntimeHooks commandHooks;

    commandHooks.engineCommand = [&](
        const SXCommand&,
        std::string&
    ) {
        ++dispatchedCommands;
        return true;
    };

    language.setHooks(commandHooks);

    check(language.invoke("onCreate", "CommandTest"),
          "Dispatch engine commands");

    check(dispatchedCommands == 3,
          "All engine commands reach handler");

    // Missing engine handler.
    language.setHooks(SXRuntimeHooks{});

    check(!language.invoke("onCreate", "CommandTest"),
          "Reject commands without an engine handler");

    check(language.hasError(),
          "Report missing engine handler");

    // Invalid sleep.
    check(!language.loadSource(R"(
        fnc onCreate("Bad") {
            Sao.sleep(-1);
        }
    )"), "Reject negative sleep");

    check(language.hasError(), "Report negative sleep error");

    check(!language.loadSource(R"(
        fnc onCreate("Bad") {
            Sao.sleep(1.5);
        }
    )"), "Reject fractional sleep");

    // Duplicate callbacks.
    check(!language.loadSource(R"(
        fnc onCreate("Duplicate") {}
        fnc onCreate("Duplicate") {}
    )"), "Reject duplicate callback");

    // Unknown callback.
    check(!language.loadSource(R"(
        fnc onSomething("Unknown") {}
    )"), "Reject unknown callback");

    // Unterminated string.
    check(!language.loadSource(
        "fnc onCreate(\"Bad\") { Sao.msg(\"unfinished); }"
    ), "Reject unterminated string");

    // Mouse button validation.
    check(language.loadSource(R"(
        fnc onMouseDown("MouseTest", mouseButtonInt) {
            Sao.msg("Mouse");
        }
    )"), "Parse mouse callback");

    language.setHooks(hooks);

    check(!language.invoke("onMouseDown", "MouseTest", "5"),
          "Reject invalid mouse button");

    check(language.invoke("onMouseDown", "MouseTest", "0"),
          "Accept left mouse button");

    std::cout << '\n';

    if (failures != 0) {
        std::cerr << failures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All SXLanguage tests passed.\n";
    return 0;
}
