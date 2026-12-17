#pragma once

#include "sao/script/ast.hpp"
#include "sao/script/token.hpp"

#include <vector>

namespace Sao {

class Parser {
public:
    explicit Parser(const std::vector<Token>& tokens);

    bool parse(
        ScriptProgram& program,
        std::vector<ScriptError>& errors
    );

private:
    const std::vector<Token>& tokens;

    std::size_t currentIndex = 0;

    const Token& current() const;
    const Token& peek(std::size_t offset = 1) const;

    bool isAtEnd() const;
    bool check(TokenType type) const;

    bool match(TokenType type);
    bool expect(
        TokenType type,
        const std::string& description,
        std::vector<ScriptError>& errors
    );

    bool parseFunction(
        ScriptProgram& program,
        std::vector<ScriptError>& errors
    );

    bool parseOutput(
        ScriptFunction& function,
        std::vector<ScriptError>& errors
    );

    bool parseBlock(
        ScriptFunction& function,
        std::vector<ScriptError>& errors
    );

    void report(
        std::vector<ScriptError>& errors,
        const std::string& message
    );
};

}
