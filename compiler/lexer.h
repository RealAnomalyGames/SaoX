#pragma once

#include <string>
#include <vector>

enum class TokenType {
    Include,
    Sao,
    Game,
    Main,
    Framerate,
    Run,

    Identifier,
    String,
    Number,

    Scope,
    LeftParen,
    RightParen,
    LeftBrace,
    RightBrace,
    Semicolon,
    Comma,
    Dot,
    Equal,

    EndOfFile,
    Invalid
};

struct Token {
    TokenType type;
    std::string value;
    int line;
    int column;
};

class Lexer {
public:
    explicit Lexer(const std::string& source);

    std::vector<Token> tokenize();

private:
    std::string source;
    std::vector<Token> tokens;

    std::size_t position = 0;
    int line = 1;
    int column = 1;

    char current() const;
    char peek(std::size_t offset = 1) const;
    char advance();

    void skipWhitespace();
    void readIdentifier();
    void readNumber();
    void readString();
    void readInclude();

    void addToken(
        TokenType type,
        const std::string& value,
        int tokenLine,
        int tokenColumn
    );
};
