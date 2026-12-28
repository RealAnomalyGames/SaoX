#include "lexer.h"
#include "parser.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cout << "Sao-1X Compiler M1\n";
        std::cout << "Usage: saox_compiler <source.sao>\n";
        return 1;
    }

    const std::string filename = argv[1];

    std::ifstream file(filename);

    if (!file.is_open()) {
        std::cerr << "Error: Could not open " << filename << "\n";
        return 1;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    const std::string source = buffer.str();

    Lexer lexer(source);
    const std::vector<Token> tokens = lexer.tokenize();

    for (const Token& token : tokens) {
        if (token.type == TokenType::Invalid) {
            std::cerr
                << "Syntax error at line " << token.line
                << ", column " << token.column
                << ": " << token.value << "\n";

            return 1;
        }
    }

    Parser parser(tokens);

    if (!parser.parse()) {
        std::cerr << "Sao-1X compilation failed:\n";
        std::cerr << parser.getError() << "\n";
        return 1;
    }

    std::cout << "Sao-1X syntax validation successful.\n";
    std::cout << "Source: " << filename << "\n";

    return 0;
}
