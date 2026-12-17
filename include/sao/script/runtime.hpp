#pragma once

#include "sao/script/token.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace Sao {

class ScriptEngine {
public:
    ScriptEngine();
    ~ScriptEngine();

    ScriptEngine(const ScriptEngine&) = delete;
    ScriptEngine& operator=(const ScriptEngine&) = delete;

    bool executeFile(
        const std::filesystem::path& file,
        std::vector<ScriptError>& errors
    );

private:
    struct RuntimeData;
    std::unique_ptr<RuntimeData> runtime;
};

}
