#include "sao/script/runtime.hpp"

#include "sao/script/lexer.hpp"
#include "sao/script/parser.hpp"

#include <fstream>
#include <iostream>
#include <sstream>

namespace Sao {

bool ScriptEngine::executeFile(
    const std::filesystem::path& file,
    std::vector<ScriptError>& errors
) {
    errors.clear();

    std::ifstream input(file, std::ios::binary);

    if (!input.is_open()) {
        errors.push_back({
            { file.string(), 1, 1 },
            "Could not open SXScript file."
        });

        return false;
    }

    std::ostringstream buffer;
    buffer << input.rdbuf();

    if (input.bad()) {
        errors.push_back({
            { file.string(), 1, 1 },
            "Failed to read SXScript file."
        });

        return false;
    }

    Lexer lexer(buffer.str(), file.string());

    std::vector<Token> tokens;

    if (!lexer.tokenize(tokens, errors)) {
        return false;
    }

    Parser parser(tokens);

    ScriptProgram program;

    if (!parser.parse(program, errors)) {
        return false;
    }

    return executeProgram(program, errors);
}

bool ScriptEngine::executeProgram(
    const ScriptProgram& program,
    std::vector<ScriptError>& errors
) {
    const ScriptFunction* entryFunction = nullptr;

    for (const auto& function : program.functions) {
        if (function.name == "main") {
            entryFunction = &function;
            break;
        }
    }

    if (entryFunction == nullptr) {
        errors.push_back({
            { "<script>", 1, 1 },
            "No main() function was found."
        });

        return false;
    }

    if (!entryFunction->parameters.empty()) {
        errors.push_back({
            { "<script>", 1, 1 },
            "The main() function cannot have parameters."
        });

        return false;
    }

    for (const auto& statement : entryFunction->statements) {
        switch (statement.channel) {
            case OutputChannel::Standard:
                std::cout << statement.text << '\n';
                break;

            case OutputChannel::Warning:
                std::cerr << "Warning: "
                          << statement.text << '\n';
                break;

            case OutputChannel::Error:
                std::cerr << "Error: "
                          << statement.text << '\n';
                break;
        }
    }

    return true;
}

}
