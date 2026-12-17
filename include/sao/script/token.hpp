#pragma once

#include <cstddef>
#include <string>

namespace Sao {

enum class TokenType {
    Identifier, Number, String,

    LeftParen, RightParen,
    LeftBrace, RightBrace,
    LeftBracket, RightBracket,

    Comma, Semicolon, Dot, Colon,

    Plus, Minus, Star, Slash, Percent, Caret,
    Equal, EqualEqual, Bang, BangEqual,
    Greater, GreaterEqual, Less, LessEqual,
    AndAnd, OrOr, DotDot, ShiftLeft,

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

    std::string toString() const {
        return location.file + ":" +
            std::to_string(location.line) + ":" +
            std::to_string(location.column) +
            ": " + message;
    }
};

}
