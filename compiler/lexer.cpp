#include "lexer.h"

#include <cctype>

Lexer::Lexer(const std::string& source)
    : source(source) {}

char Lexer::current() const {
    if (position >= source.size()) {
        return '\0';
    }

    return source[position];
}

char Lexer::peek(std::size_t offset) const {
    if (position + offset >= source.size()) {
        return '\0';
    }

    return source[position + offset];
}

char Lexer::advance() {
    char value = current();

    if (value == '\n') {
        line++;
        column = 1;
    }
    else {
        column++;
    }

    if (position < source.size()) {
        position++;
    }

    return value;
}

void Lexer::addToken(
    TokenType type,
    const std::string& value,
    int tokenLine,
    int tokenColumn
) {
    tokens.push_back({
        type,
        value,
        tokenLine,
        tokenColumn
    });
}

void Lexer::skipWhitespace() {
    while (std::isspace(
        static_cast<unsigned char>(current())
    )) {
        advance();
    }
}

void Lexer::readIdentifier() {
    int tokenLine = line;
    int tokenColumn = column;

    std::string value;

    while (
        std::isalnum(static_cast<unsigned char>(current())) ||
        current() == '_'
    ) {
        value += advance();
    }

    TokenType type = TokenType::Identifier;

    if (value == "sao") type = TokenType::Sao;
    else if (value == "Game") type = TokenType::Game;
    else if (value == "main") type = TokenType::Main;
    else if (value == "framerate") type = TokenType::Framerate;
    else if (value == "run") type = TokenType::Run;

    addToken(type, value, tokenLine, tokenColumn);
}

void Lexer::readNumber() {
    int tokenLine = line;
    int tokenColumn = column;

    std::string value;

    while (
        std::isdigit(static_cast<unsigned char>(current()))
    ) {
        value += advance();
    }

    addToken(
        TokenType::Number,
        value,
        tokenLine,
        tokenColumn
    );
}

void Lexer::readString() {
    int tokenLine = line;
    int tokenColumn = column;

    advance();

    std::string value;

    while (current() != '"' && current() != '\0') {
        if (current() == '\\' && peek() == '"') {
            advance();
            value += advance();
        }
        else {
            value += advance();
        }
    }

    if (current() == '"') {
        advance();

        addToken(
            TokenType::String,
            value,
            tokenLine,
            tokenColumn
        );
    }
    else {
        addToken(
            TokenType::Invalid,
            "Unterminated string",
            tokenLine,
            tokenColumn
        );
    }
}

void Lexer::readInclude() {
    int tokenLine = line;
    int tokenColumn = column;

    advance();

    while (current() == ' ' || current() == '\t') {
        advance();
    }

    if (current() != 'i') {
        addToken(TokenType::Invalid, "Invalid preprocessor directive",
                 tokenLine, tokenColumn);
        return;
    }

    std::string directive;

    while (std::isalpha(static_cast<unsigned char>(current()))) {
        directive += advance();
    }

    if (directive != "include") {
        addToken(TokenType::Invalid, "Unsupported preprocessor directive",
                 tokenLine, tokenColumn);
        return;
    }

    while (current() == ' ' || current() == '\t') {
        advance();
    }

    if (current() != '<') {
        addToken(TokenType::Invalid, "Expected <sao.h>",
                 tokenLine, tokenColumn);
        return;
    }

    advance();

    std::string header;

    while (current() != '>' && current() != '\0') {
        header += advance();
    }

    if (current() == '>') {
        advance();
    }

    if (header != "sao.h") {
        addToken(TokenType::Invalid, "Only sao.h is supported",
                 tokenLine, tokenColumn);
        return;
    }

    addToken(
        TokenType::Include,
        header,
        tokenLine,
        tokenColumn
    );
}

std::vector<Token> Lexer::tokenize() {
    while (current() != '\0') {
        skipWhitespace();

        if (current() == '\0') {
            break;
        }

        int tokenLine = line;
        int tokenColumn = column;

        if (current() == '#') {
            readInclude();
            continue;
        }

        if (
            std::isalpha(static_cast<unsigned char>(current())) ||
            current() == '_'
        ) {
            readIdentifier();
            continue;
        }

        if (std::isdigit(static_cast<unsigned char>(current()))) {
            readNumber();
            continue;
        }

        if (current() == '"') {
            readString();
            continue;
        }

        if (current() == ':' && peek() == ':') {
            advance();
            advance();
            addToken(TokenType::Scope, "::", tokenLine, tokenColumn);
            continue;
        }

        switch (current()) {
        case '(':
            advance();
            addToken(TokenType::LeftParen, "(", tokenLine, tokenColumn);
            break;

        case ')':
            advance();
            addToken(TokenType::RightParen, ")", tokenLine, tokenColumn);
            break;

        case '{':
            advance();
            addToken(TokenType::LeftBrace, "{", tokenLine, tokenColumn);
            break;

        case '}':
            advance();
            addToken(TokenType::RightBrace, "}", tokenLine, tokenColumn);
            break;

        case ';':
            advance();
            addToken(TokenType::Semicolon, ";", tokenLine, tokenColumn);
            break;

        case ',':
            advance();
            addToken(TokenType::Comma, ",", tokenLine, tokenColumn);
            break;

        case '.':
            advance();
            addToken(TokenType::Dot, ".", tokenLine, tokenColumn);
            break;

        case '=':
            advance();
            addToken(TokenType::Equal, "=", tokenLine, tokenColumn);
            break;

        case '/':
            if (peek() == '/') {
                while (current() != '\n' && current() != '\0') {
                    advance();
                }
            }
            else {
                advance();
                addToken(TokenType::Invalid, "/", tokenLine, tokenColumn);
            }
            break;

        default: {
            std::string invalid(1, advance());

            addToken(
                TokenType::Invalid,
                invalid,
                tokenLine,
                tokenColumn
            );
            break;
        }
        }
    }

    addToken(TokenType::EndOfFile, "", line, column);

    return tokens;
}
