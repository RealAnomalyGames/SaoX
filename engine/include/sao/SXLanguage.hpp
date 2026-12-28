#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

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
    AddPosition,
    SetRandomPosition
};

enum class SXCallbackArgument {
    None,
    MouseButton,
    KeyCode,
    CollidedObject
};

struct SXCommand {
    SXCommandType type{};
    std::vector<std::string> arguments;
    std::size_t line = 1;
};

struct SXCallback {
    std::string name;
    std::string target;
    SXCallbackArgument argumentType = SXCallbackArgument::None;
    std::string argumentValue;
    std::vector<SXCommand> commands;
    std::size_t line = 1;
};

struct SXRuntimeHooks {
    std::function<void(const std::string&)> message;
    std::function<void()> clearMessage;
    std::function<void(const std::string&)> changeScene;
    std::function<void()> exit;

    // Returns false when the engine cannot execute the command.
    std::function<bool(const SXCommand&, std::string&)> engineCommand;
};

class SXLanguage {
public:
    SXLanguage() = default;

    bool loadFile(const std::filesystem::path& path);
    bool loadSource(const std::string& source);

    void setHooks(SXRuntimeHooks hooks);

    // Invokes all matching callbacks. The target is the object or scene name.
    bool invoke(
        const std::string& callbackName,
        const std::string& target,
        const std::string& eventArgument = ""
    );

    // Call once per game frame. Sleeping callbacks resume automatically.
    void update();

    const std::vector<SXCallback>& callbacks() const;

    const std::string& error() const;
    bool hasError() const;
    void clearError();

    std::uint64_t currentFrame() const;
    std::size_t activeCallbackCount() const;

private:
    struct Token {
        std::string value;
        std::size_t line = 1;
        bool isString = false;
    };

    struct Execution {
        std::size_t callbackIndex = 0;
        std::size_t commandIndex = 0;
        std::uint64_t wakeFrame = 0;
        std::string eventArgument;
        bool sleeping = false;
    };

    std::vector<Token> tokens;
    std::size_t tokenPosition = 0;

    std::vector<SXCallback> registeredCallbacks;
    std::deque<Execution> executions;

    SXRuntimeHooks hooks;

    std::filesystem::path sourcePath;
    std::string lastError;

    std::uint64_t frameCounter = 0;

    bool tokenize(const std::string& source);
    bool parse();
    bool parseCallback(SXCallback& callback);
    bool parseCommand(SXCommand& command);

    bool expect(const std::string& value);
    bool expectIdentifier(std::string& value);
    bool expectString(std::string& value);
    bool expectNumber(std::string& value);
    bool expectAtom(std::string& value);

    bool execute(Execution& execution, const SXCommand& command);
    void executeReady(Execution& execution);

    void setError(std::size_t line, const std::string& message);
    bool atEnd() const;
    const Token* peek(std::size_t offset = 0) const;
};

}
