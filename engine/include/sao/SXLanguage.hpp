#pragma once

#include <string>
#include <vector>
#include <functional>
#include <filesystem>
#include <cstddef>
#include <cstdint>

namespace Sao {

enum class SXCommandType {
    Message,
    Sleep,
    ChangeScene,
    Exit,
    CreateObject,
    DestroyObject,
    SetBackground,
    PlaySound,
    SetMovement,
    SetHorizontalMovement,
    SetVerticalMovement,
    SetPosition,
    AddPosition
};

struct SXCommand {
    SXCommandType type{};
    std::vector<std::string> arguments;
    std::size_t line = 1;
};

struct SXCallback {
    std::string name;
    std::string target;
    std::vector<SXCommand> commands;
    std::size_t line = 1;
};

struct SXRuntimeHooks {
    std::function<void(const std::string&)> message;
    std::function<void(const std::string&)> changeScene;
    std::function<void()> exit;
    std::function<void(const SXCommand&)> engineCommand;
};

class SXLanguage {
public:
    bool loadFile(const std::filesystem::path& path);
    bool loadSource(const std::string& source);

    bool invoke(
        const std::string& callback,
        const std::string& target
    );

    void update();

    void setHooks(SXRuntimeHooks hooks);

    const std::vector<SXCallback>& callbacks() const;

    const std::string& error() const;
    bool hasError() const;

    void clearError();

private:
    struct Token {
        std::string value;
        std::size_t line = 1;
    };

    bool tokenize(const std::string& source);
    bool parse();
    bool parseCallback();
    bool parseCommand(SXCommand& command);

    bool expect(const std::string& value);
    bool expectIdentifier(std::string& value);
    bool expectString(std::string& value);
    bool expectNumber(std::string& value);

    bool execute(const SXCommand& command);

    void setError(
        std::size_t line,
        const std::string& message
    );

    std::vector<Token> tokens;
    std::size_t tokenPosition = 0;

    std::vector<SXCallback> registeredCallbacks;

    SXRuntimeHooks hooks;

    std::string lastError;

    std::uint64_t frameCounter = 0;
    std::uint64_t wakeFrame = 0;
    bool sleeping = false;
    bool running = false;

    std::size_t activeCallback = 0;
    std::size_t activeCommand = 0;
};

}
