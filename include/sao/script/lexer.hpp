#pragma once

#include "sao/script/token.hpp"

#include <string>
#include <vector>

namespace Sao {

class Lexer {
public:
    explicit Lexer(std::string source, std::string filename);

    bool tokenize(
        std::vector<Token>& tokens,
        std::vector<ScriptError>& errors
    );

private:
    std::string source;
    std::string filename;

    std::size_t position = 0;
    std::size_t line = 1;
    std::size_t column = 1;

    char current() const;
    char peek(std::size_t offset = 1) const;

    bool isAtEnd() const;
    char advance();

    void skipWhitespace();

    bool readIdentifier(
        std::vector<Token>& tokens
    );

    bool readNumber(
        std::vector<Token>& tokens,
        std::vector<ScriptError>& errors
    );

    bool readString(
        std::vector<Token>& tokens,
        std::vector<ScriptError>& errors
    );

    SourceLocation location() const;

    void addToken(
        std::vector<Token>& tokens,
        TokenType type,
        const std::string& text,
        const SourceLocation& location
    );
};

}
