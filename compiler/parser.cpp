#include "parser.h"

#include <limits>
#include <cstdlib>

Parser::Parser(const std::vector<Token>& tokens)
    : tokens(tokens) {}

const Token& Parser::current() const {
    return tokens[position];
}

const Token& Parser::peek(std::size_t offset) const {
    const std::size_t index = position + offset;

    if (index >= tokens.size()) {
        return tokens.back();
    }

    return tokens[index];
}

bool Parser::match(TokenType type) {
    if (current().type != type) {
        return false;
    }

    position++;
    return true;
}

bool Parser::expect(
    TokenType type,
    const std::string& message
) {
    if (match(type)) {
        return true;
    }

    fail(message);
    return false;
}

void Parser::fail(const std::string& message) {
    if (!error.empty()) {
        return;
    }

    error =
        "Line " + std::to_string(current().line) +
        ", column " + std::to_string(current().column) +
        ": " + message;
}

const std::string& Parser::getError() const {
    return error;
}

bool Parser::parse() {
    position = 0;
    error.clear();

    hasGame = false;
    hasFramerate = false;
    hasRun = false;
    gameVariable.clear();

    return parseProgram();
}

bool Parser::parseProgram() {
    if (!parseInclude()) {
        return false;
    }

    if (!parseMain()) {
        return false;
    }

    if (!expect(
        TokenType::EndOfFile,
        "Unexpected content after main()"
    )) {
        return false;
    }

    if (!hasGame) {
        fail("A sao::Game declaration is required.");
        return false;
    }

    if (!hasFramerate) {
        fail("A game.framerate assignment is required.");
        return false;
    }

    if (!hasRun) {
        fail("A game.run() statement is required.");
        return false;
    }

    return true;
}

bool Parser::parseInclude() {
    if (!expect(
        TokenType::Include,
        "Expected #include <sao.h>"
    )) {
        return false;
    }

    return true;
}

bool Parser::parseMain() {
    if (!expect(
        TokenType::Identifier,
        "Expected int before main()"
    )) {
        return false;
    }

    if (tokens[position - 1].value != "int") {
        fail("The entry point must be int main().");
        return false;
    }

    if (!expect(TokenType::Main, "Expected main")) {
        return false;
    }

    if (!expect(TokenType::LeftParen, "Expected '('")) {
        return false;
    }

    if (!expect(TokenType::RightParen, "Expected ')'")) {
        return false;
    }

    if (!expect(TokenType::LeftBrace, "Expected '{'")) {
        return false;
    }

    while (current().type != TokenType::RightBrace) {
        if (current().type == TokenType::EndOfFile) {
            fail("Expected '}' to close main().");
            return false;
        }

        if (current().type == TokenType::Sao) {
            if (!parseGameDeclaration()) {
                return false;
            }
        }
        else if (
            current().type == TokenType::Identifier &&
            peek().type == TokenType::Dot &&
            peek(2).type == TokenType::Framerate
        ) {
            if (!parseFramerateAssignment()) {
                return false;
            }
        }
        else if (
            current().type == TokenType::Identifier &&
            peek().type == TokenType::Dot &&
            peek(2).type == TokenType::Run
        ) {
            if (!parseRunStatement()) {
                return false;
            }
        }
        else {
            fail("Unsupported Sao-1X statement.");
            return false;
        }
    }

    if (!expect(TokenType::RightBrace, "Expected '}'")) {
        return false;
    }

    return true;
}

bool Parser::parseGameDeclaration() {
    if (!expect(TokenType::Sao, "Expected sao")) {
        return false;
    }

    if (!expect(TokenType::Scope, "Expected '::'")) {
        return false;
    }

    if (!expect(TokenType::Game, "Expected Game")) {
        return false;
    }

    if (!expect(TokenType::Identifier, "Expected a game variable name")) {
        return false;
    }

    if (!expect(TokenType::LeftParen, "Expected '('")) {
        return false;
    }

    if (!expect(TokenType::String, "Expected a game title string")) {
        return false;
    }

    if (!expect(TokenType::Comma, "Expected ','")) {
        return false;
    }

    if (!expect(TokenType::Number, "Expected window width")) {
        return false;
    }

    if (!expect(TokenType::Comma, "Expected ','")) {
        return false;
    }

    if (!expect(TokenType::Number, "Expected window height")) {
        return false;
    }

    if (!expect(TokenType::RightParen, "Expected ')'")) {
        return false;
    }

    if (!expect(TokenType::Semicolon, "Expected ';'")) {
        return false;
    }

    if (hasGame) {
        fail("Only one game declaration is supported in M1.");
        return false;
    }

    hasGame = true;
    gameVariable = tokens[position - 1].value;
    return true;
}

bool Parser::parseFramerateAssignment() {
    if (!expect(TokenType::Identifier, "Expected game variable")) {
        return false;
    }

    if (!expect(TokenType::Dot, "Expected '.'")) {
        return false;
    }

    if (!expect(TokenType::Framerate, "Expected framerate")) {
        return false;
    }

    if (!expect(TokenType::Equal, "Expected '='")) {
        return false;
    }

    if (!expect(TokenType::Number, "Expected a numeric framerate")) {
        return false;
    }

    const std::string value = tokens[position - 1].value;
    const long framerate = std::strtol(value.c_str(), nullptr, 10);

    if (framerate < 1 || framerate > 1000) {
        fail("Framerate must be between 1 and 1000.");
        return false;
    }

    if (!expect(TokenType::Semicolon, "Expected ';'")) {
        return false;
    }

    if (hasFramerate) {
        fail("Framerate can only be assigned once in M1.");
        return false;
    }

    hasFramerate = true;
    if (!hasGame || tokens[position - 1].value != gameVariable) {
        fail("Framerate must reference the declared game.");
        return false;
    }
    return true;
}

bool Parser::parseRunStatement() {
    if (!expect(TokenType::Identifier, "Expected game variable")) {
        return false;
    }

    if (!expect(TokenType::Dot, "Expected '.'")) {
        return false;
    }

    if (!expect(TokenType::Run, "Expected run")) {
        return false;
    }

    if (!expect(TokenType::LeftParen, "Expected '('")) {
        return false;
    }

    if (!expect(TokenType::RightParen, "Expected ')'")) {
        return false;
    }

    if (!expect(TokenType::Semicolon, "Expected ';'")) {
        return false;
    }

    if (hasRun) {
        fail("game.run() can only be called once in M1.");
        return false;
    }

    hasRun = true;
    if (!hasGame || tokens[position - 1].value != gameVariable) {
        fail("run() must reference the declared game.");
        return false;
    }
    return true;
}
