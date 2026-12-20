#pragma once

#include "sao/script/token.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace Sao {

using ScriptArgument = std::variant<std::monostate, double, std::string, bool>;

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

private:
    struct RuntimeData;
    std::unique_ptr<RuntimeData> runtime;
};

}
