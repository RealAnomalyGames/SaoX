#include "sao/script/parser.hpp"

namespace Sao {

Parser::Parser(const std::vector<Token>& tokens)
    : tokens(tokens) {
}

const Token& Parser::current() const {
    return tokens[currentIndex];
}

const Token& Parser::peek(std::size_t offset) const {
    std::size_t index = currentIndex + offset;

    if (index >= tokens.size()) {
        return tokens.back();
    }

    return tokens[index];
}

bool Parser::isAtEnd() const {
    return current().type == TokenType::EndOfFile;
}

bool Parser::check(TokenType type) const {
    return current().type == type;
}

bool Parser::match(TokenType type) {
    if (!check(type)) {
        return false;
    }

    if (!isAtEnd()) {
        ++currentIndex;
    }

    return true;
}

bool Parser::expect(
    TokenType type,
    const std::string& description,
    std::vector<ScriptError>& errors
) {
    if (match(type)) {
        return true;
    }

    report(
        errors,
        "Expected " + description + "."
    );

    return false;
}

void Parser::report(
    std::vector<ScriptError>& errors,
    const std::string& message
) {
    errors.push_back({
        current().location,
        message
    });
}

bool Parser::parse(
    ScriptProgram& program,
    std::vector<ScriptError>& errors
) {
    program.functions.clear();
    errors.clear();

    while (!isAtEnd()) {
        if (!parseFunction(program, errors)) {
            return false;
        }
    }

    return true;
}

bool Parser::parseFunction(
    ScriptProgram& program,
    std::vector<ScriptError>& errors
) {
    if (!check(TokenType::Identifier) ||
        (current().text != "func" &&
         current().text != "Func")) {
        report(errors, "Expected a function declaration.");
        return false;
    }

    ++currentIndex;

    if (!check(TokenType::Identifier)) {
        report(errors, "Expected a function name.");
        return false;
    }

    ScriptFunction function;
    function.name = current().text;
    ++currentIndex;

    if (!expect(
        TokenType::LeftParen,
        "'(' after function name",
        errors
    )) {
        return false;
    }

    if (!check(TokenType::RightParen)) {
        while (true) {
            if (!check(TokenType::Identifier)) {
                report(errors, "Expected a parameter name.");
                return false;
            }

            function.parameters.push_back(current().text);
            ++currentIndex;

            if (!match(TokenType::Comma)) {
                break;
            }
        }
    }

    if (!expect(
        TokenType::RightParen,
        "')' after function parameters",
        errors
    )) {
        return false;
    }

    if (!parseBlock(function, errors)) {
        return false;
    }

    for (const auto& existing : program.functions) {
        if (existing.name == function.name) {
            report(
                errors,
                "Function '" + function.name +
                "' has already been declared."
            );
            return false;
        }
    }

    program.functions.push_back(std::move(function));
    return true;
}

bool Parser::parseBlock(
    ScriptFunction& function,
    std::vector<ScriptError>& errors
) {
    if (!expect(
        TokenType::LeftBrace,
        "'{' to begin function body",
        errors
    )) {
        return false;
    }

    while (!check(TokenType::RightBrace) && !isAtEnd()) {
        if (!parseOutput(function, errors)) {
            return false;
        }
    }

    return expect(
        TokenType::RightBrace,
        "'}' to end function body",
        errors
    );
}

bool Parser::parseOutput(
    ScriptFunction& function,
    std::vector<ScriptError>& errors
) {
    if (!check(TokenType::Identifier)) {
        report(errors, "Expected a statement.");
        return false;
    }

    std::string channelName = current().text;
    OutputChannel channel;

    if (channelName == "stdout") {
        channel = OutputChannel::Standard;
    } else if (channelName == "stdwarn") {
        channel = OutputChannel::Warning;
    } else if (channelName == "stderr") {
        channel = OutputChannel::Error;
    } else {
        report(
            errors,
            "Unsupported statement '" + channelName +
            "' in the current SXScript version."
        );
        return false;
    }

    ++currentIndex;

    if (!expect(
        TokenType::ShiftLeft,
        "'<<' after output channel",
        errors
    )) {
        return false;
    }

    if (!check(TokenType::String)) {
        report(
            errors,
            "Expected a string literal after the output operator."
        );
        return false;
    }

    OutputStatement statement;
    statement.channel = channel;
    statement.text = current().text;

    ++currentIndex;

    if (!expect(
        TokenType::Semicolon,
        "';' after output statement",
        errors
    )) {
        return false;
    }

    function.statements.push_back(std::move(statement));
    return true;
}

}
