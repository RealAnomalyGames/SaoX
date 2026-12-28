#pragma once

#include <string>
#include <vector>
#include <functional>
#include <filesystem>
#include <cstddef>

namespace Sao {

struct SXCommand {
    std::string source;
    std::size_t line = 1;
};

struct SXCallback {
    std::string name;
    std::string objectName;
    std::string argument;
    std::vector<SXCommand> commands;
    std::size_t line = 1;
};

class SXLanguage {
public:
    using MessageHandler =
        std::function<void(const std::string&)>;

    using SceneHandler =
        std::function<void(const std::string&)>;

    using ExitHandler =
        std::function<void()>;

    using CommandHandler =
        std::function<void(const SXCommand&)>;

    bool loadFile(const std::filesystem::path& path);

    bool loadSource(const std::string& source);

    bool invoke(
        const std::string& callbackName,
        const std::string& objectName
    );

    void setMessageHandler(MessageHandler handler);
    void setSceneHandler(SceneHandler handler);
    void setExitHandler(ExitHandler handler);
    void setCommandHandler(CommandHandler handler);

    const std::vector<SXCallback>& callbacks() const;

    const std::string& error() const;

    bool hasError() const;

private:
    bool parse(const std::string& source);

    bool validateCommand(
        const SXCommand& command
    );

    bool executeCommand(
        const SXCommand& command
    );

    void setError(
        std::size_t line,
        const std::string& message
    );

    std::vector<SXCallback> registeredCallbacks;

    MessageHandler messageHandler;
    SceneHandler sceneHandler;
    ExitHandler exitHandler;
    CommandHandler commandHandler;

    std::string lastError;
};

}
