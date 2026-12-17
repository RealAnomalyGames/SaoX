#include "sao/script/lexer.hpp"

#include <cctype>
#include <utility>

namespace Sao {

std::string ScriptError::toString() const {
    return location.file + ":" +
        std::to_string(location.line) + ":" +
        std::to_string(location.column) +
        ": " + message;
}

Lexer::Lexer(std::string source, std::string filename)
    : source(std::move(source)),
      filename(std::move(filename)) {
}

char Lexer::current() const {
    if (isAtEnd()) {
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

bool Lexer::isAtEnd() const {
    return position >= source.size();
}

char Lexer::advance() {
    if (isAtEnd()) {
        return '\0';
    }

    char result = source[position++];

    if (result == '\n') {
        ++line;
        column = 1;
    } else {
        ++column;
    }

    return result;
}

SourceLocation Lexer::location() const {
    return { filename, line, column };
}

void Lexer::addToken(
    std::vector<Token>& tokens,
    TokenType type,
    const std::string& text,
    const SourceLocation& tokenLocation
) {
    tokens.push_back({ type, text, tokenLocation });
}

void Lexer::skipWhitespace() {
    while (!isAtEnd() &&
           std::isspace(static_cast<unsigned char>(current()))) {
        advance();
    }
}

bool Lexer::readIdentifier(std::vector<Token>& tokens) {
    SourceLocation start = location();
    std::string text;

    while (!isAtEnd()) {
        char c = current();

        if (!std::isalnum(static_cast<unsigned char>(c)) &&
            c != '_') {
            break;
        }

        text += advance();
    }

    addToken(tokens, TokenType::Identifier, text, start);
    return true;
}

bool Lexer::readNumber(
    std::vector<Token>& tokens,
    std::vector<ScriptError>& errors
) {
    SourceLocation start = location();
    std::string text;
    bool decimalPoint = false;

    while (!isAtEnd()) {
        char c = current();

        if (std::isdigit(static_cast<unsigned char>(c))) {
            text += advance();
            continue;
        }

        if (c == '.' && !decimalPoint &&
            std::isdigit(static_cast<unsigned char>(peek()))) {
            decimalPoint = true;
            text += advance();
            continue;
        }

        break;
    }

    if (text.empty()) {
        errors.push_back({ start, "Invalid number." });
        return false;
    }

    addToken(tokens, TokenType::Number, text, start);
    return true;
}

bool Lexer::readString(
    std::vector<Token>& tokens,
    std::vector<ScriptError>& errors
) {
    SourceLocation start = location();

    advance();

    std::string text;

    while (!isAtEnd() && current() != '"') {
        char c = advance();

        if (c == '\n') {
            errors.push_back({
                start,
                "Unterminated string literal."
            });
            return false;
        }

        if (c == '\\') {
            if (isAtEnd()) {
                errors.push_back({
                    start,
                    "Unterminated escape sequence."
                });
                return false;
            }

            char escaped = advance();

            switch (escaped) {
                case 'n':
                    text += '\n';
                    break;

                case 't':
                    text += '\t';
                    break;

                case 'r':
                    text += '\r';
                    break;

                case '\\':
                    text += '\\';
                    break;

                case '"':
                    text += '"';
                    break;

                default:
                    errors.push_back({
                        location(),
                        "Unknown string escape sequence."
                    });
                    return false;
            }
        } else {
            text += c;
        }
    }

    if (isAtEnd()) {
        errors.push_back({
            start,
            "Unterminated string literal."
        });
        return false;
    }

    advance();

    addToken(tokens, TokenType::String, text, start);
    return true;
}

bool Lexer::tokenize(
    std::vector<Token>& tokens,
    std::vector<ScriptError>& errors
) {
    tokens.clear();
    errors.clear();

    while (!isAtEnd()) {
        skipWhitespace();

        if (isAtEnd()) {
            break;
        }

        SourceLocation start = location();
        char c = current();

        if (std::isalpha(static_cast<unsigned char>(c)) ||
            c == '_') {
            readIdentifier(tokens);
            continue;
        }

        if (std::isdigit(static_cast<unsigned char>(c))) {
            if (!readNumber(tokens, errors)) {
                return false;
            }
            continue;
        }

        if (c == '"') {
            if (!readString(tokens, errors)) {
                return false;
            }
            continue;
        }

        advance();

        switch (c) {
            case '(':
                addToken(tokens, TokenType::LeftParen, "(", start);
                break;

            case ')':
                addToken(tokens, TokenType::RightParen, ")", start);
                break;

            case '{':
                addToken(tokens, TokenType::LeftBrace, "{", start);
                break;

            case '}':
                addToken(tokens, TokenType::RightBrace, "}", start);
                break;

            case ',':
                addToken(tokens, TokenType::Comma, ",", start);
                break;

            case ';':
                addToken(tokens, TokenType::Semicolon, ";", start);
                break;

            case '<':
                if (current() == '<') {
                    advance();
                    addToken(
                        tokens,
                        TokenType::ShiftLeft,
                        "<<",
                        start
                    );
                } else {
                    errors.push_back({
                        start,
                        "Unexpected '<'. Expected '<<'."
                    });
                    return false;
                }
                break;

            default:
                errors.push_back({
                    start,
                    std::string("Unexpected character: '") + c + "'."
                });
                return false;
        }
    }

    tokens.push_back({
        TokenType::EndOfFile,
        "",
        location()
    });

    return true;
}

}
