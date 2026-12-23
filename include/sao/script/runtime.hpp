#pragma once

#include "sao/script/token.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace Sao {

using ScriptArgument = std::variant<std::monostate, double, std::string, bool>;

// Host functions supplied by ProjectRuntime. They are deliberately narrow:
// SXScript controls project lifecycle without depending on rendering/input APIs.
struct ScriptHost {
    std::function<void(const std::string&)> changeScene;
    std::function<void(const std::string&)> pauseTo;
    std::function<void()> prevScene;
    std::function<double()> sceneTimer;
    std::function<void()> resetSceneTimer;
    std::function<void(const std::string&)> cloneObject;
    std::function<void()> destroyCurrentObject;
    std::function<void(const std::string&)> broadcast;
    std::function<void()> requestExit;
};

class ScriptEngine {
public:
    ScriptEngine();
    ~ScriptEngine();

    ScriptEngine(const ScriptEngine&) = delete;
    ScriptEngine& operator=(const ScriptEngine&) = delete;

    // Compatibility entry point: loads and runs a file's main() once.
    bool executeFile(
        const std::filesystem::path& file,
        std::vector<ScriptError>& errors
    );

    // Persistent session API used by the scene/object runtime.
    bool loadFile(
        const std::filesystem::path& file,
        std::vector<ScriptError>& errors
    );
    bool run(std::vector<ScriptError>& errors);
    bool invokeFunction(
        const std::string& name,
        const std::vector<ScriptArgument>& arguments,
        std::vector<ScriptError>& errors
    );
    bool hasFunction(const std::string& name) const;
    void reset();
    void setHost(ScriptHost host);

private:
    struct RuntimeData;
    std::unique_ptr<RuntimeData> runtime;
};

}
