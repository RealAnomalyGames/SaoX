#pragma once

#include <cstddef>
#include <string>

namespace Sao {

enum class TokenType {
    Identifier,
    Number,
    String,

    LeftParen,
    RightParen,
    LeftBrace,
    RightBrace,
    Comma,
    Semicolon,
    ShiftLeft,

    EndOfFile
};

struct SourceLocation {
    std::string file;
    std::size_t line = 1;
    std::size_t column = 1;
};

struct Token {
    TokenType type = TokenType::EndOfFile;
    std::string text;
    SourceLocation location;
};

struct ScriptError {
    SourceLocation location;
    std::string message;

    std::string toString() const;
};

}
