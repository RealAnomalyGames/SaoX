#pragma once

#include "lexer.h"

#include <string>
#include <vector>

class Parser {
public:
    explicit Parser(const std::vector<Token>& tokens);

    bool parse();

    const std::string& getError() const;

private:
    const std::vector<Token>& tokens;

    std::size_t position = 0;
    std::string error;
    std::string gameVariable;

    const Token& current() const;
    const Token& peek(std::size_t offset = 1) const;

    bool match(TokenType type);
    bool expect(TokenType type, const std::string& message);

    bool parseProgram();
    bool parseInclude();
    bool parseMain();
    bool parseGameDeclaration();
    bool parseFramerateAssignment();
    bool parseRunStatement();

    void fail(const std::string& message);

    bool hasGame = false;
    bool hasFramerate = false;
    bool hasRun = false;
};
