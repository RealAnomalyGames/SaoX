#pragma once

#include <string>
#include <vector>

namespace Sao {

enum class OutputChannel {
    Standard,
    Warning,
    Error
};

struct OutputStatement {
    OutputChannel channel = OutputChannel::Standard;
    std::string text;
};

struct ScriptFunction {
    std::string name;
    std::vector<std::string> parameters;
    std::vector<OutputStatement> statements;
};

struct ScriptProgram {
    std::vector<ScriptFunction> functions;
};

}
