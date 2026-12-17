#pragma once

#include "sao/script/ast.hpp"
#include "sao/script/token.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace Sao {

class ScriptEngine {
public:
    bool executeFile(
        const std::filesystem::path& file,
        std::vector<ScriptError>& errors
    );

private:
    bool executeProgram(
        const ScriptProgram& program,
        std::vector<ScriptError>& errors
    );
};

}
