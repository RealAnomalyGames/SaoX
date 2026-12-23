
#include "sao/script/runtime.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <variant>

namespace Sao {
namespace {

// ============================================================
// LEXER
// ============================================================

class Lexer {
public:
    Lexer(const std::string& source, const std::string& filename)
        : source(source), filename(filename) {}

    bool tokenize(
        std::vector<Token>& tokens,
        std::vector<ScriptError>& errors
    ) {
        this->errors = &errors;
        tokens.clear();

        while (!atEnd()) {
            skipWhitespace();

            if (atEnd()) break;

            SourceLocation start = location();
            char c = current();

            if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
                identifier(tokens);
                continue;
            }

            if (std::isdigit(static_cast<unsigned char>(c))) {
                number(tokens, start);
                continue;
            }

            if (c == '"') {
                if (!string(tokens, start)) return false;
                continue;
            }

            advance();

            switch (c) {
                case '(': add(tokens, TokenType::LeftParen, "(", start); break;
                case ')': add(tokens, TokenType::RightParen, ")", start); break;
                case '{': add(tokens, TokenType::LeftBrace, "{", start); break;
                case '}': add(tokens, TokenType::RightBrace, "}", start); break;
                case '[': add(tokens, TokenType::LeftBracket, "[", start); break;
                case ']': add(tokens, TokenType::RightBracket, "]", start); break;
                case ',': add(tokens, TokenType::Comma, ",", start); break;
                case ';': add(tokens, TokenType::Semicolon, ";", start); break;
                case ':': add(tokens, TokenType::Colon, ":", start); break;
                case '+': add(tokens, TokenType::Plus, "+", start); break;
                case '-': add(tokens, TokenType::Minus, "-", start); break;
                case '*': add(tokens, TokenType::Star, "*", start); break;
                case '/': add(tokens, TokenType::Slash, "/", start); break;
                case '%': add(tokens, TokenType::Percent, "%", start); break;
                case '^': add(tokens, TokenType::Caret, "^", start); break;

                case '.':
                    if (match('.'))
                        add(tokens, TokenType::DotDot, "..", start);
                    else
                        add(tokens, TokenType::Dot, ".", start);
                    break;

                case '=':
                    if (match('='))
                        add(tokens, TokenType::EqualEqual, "==", start);
                    else
                        add(tokens, TokenType::Equal, "=", start);
                    break;

                case '!':
                    if (match('='))
                        add(tokens, TokenType::BangEqual, "!=", start);
                    else
                        add(tokens, TokenType::Bang, "!", start);
                    break;

                case '>':
                    if (match('='))
                        add(tokens, TokenType::GreaterEqual, ">=", start);
                    else
                        add(tokens, TokenType::Greater, ">", start);
                    break;

                case '<':
                    if (match('<'))
                        add(tokens, TokenType::ShiftLeft, "<<", start);
                    else if (match('='))
                        add(tokens, TokenType::LessEqual, "<=", start);
                    else
                        add(tokens, TokenType::Less, "<", start);
                    break;

                case '&':
                    if (match('&'))
                        add(tokens, TokenType::AndAnd, "&&", start);
                    else
                        return fail(start, "Expected '&&'.");
                    break;

                case '|':
                    if (match('|'))
                        add(tokens, TokenType::OrOr, "||", start);
                    else
                        return fail(start, "Expected '||'.");
                    break;

                default:
                    return fail(
                        start,
                        std::string("Unexpected character '") + c + "'."
                    );
            }
        }

        tokens.push_back({
            TokenType::EndOfFile,
            "",
            location()
        });

        return true;
    }

private:
    const std::string& source;
    const std::string& filename;
    std::vector<ScriptError>* errors = nullptr;

    std::size_t pos = 0;
    std::size_t line = 1;
    std::size_t col = 1;

    std::string matchText;

    bool atEnd() const {
        return pos >= source.size();
    }

    char current() const {
        return atEnd() ? '\0' : source[pos];
    }

    char peek(std::size_t offset = 1) const {
        return pos + offset >= source.size() ? '\0' : source[pos + offset];
    }

    char advance() {
        if (atEnd()) return '\0';

        char c = source[pos++];

        if (c == '\n') {
            ++line;
            col = 1;
        } else {
            ++col;
        }

        return c;
    }

    bool match(char c) {
        if (current() != c) return false;

        advance();
        return true;
    }

    SourceLocation location() const {
        return { filename, line, col };
    }

    void add(
        std::vector<Token>& tokens,
        TokenType type,
        const std::string& text,
        const SourceLocation& loc
    ) {
        tokens.push_back({ type, text, loc });
    }

    bool fail(const SourceLocation& loc, const std::string& message) {
        errors->push_back({ loc, message });
        return false;
    }

    void skipWhitespace() {
        while (!atEnd() &&
               std::isspace(static_cast<unsigned char>(current()))) {
            advance();
        }
    }

    void identifier(std::vector<Token>& tokens) {
        SourceLocation start = location();
        std::string text;

        while (!atEnd()) {
            char c = current();

            if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_')
                break;

            text += advance();
        }

        add(tokens, TokenType::Identifier, text, start);
    }

    void number(
        std::vector<Token>& tokens,
        const SourceLocation& start
    ) {
        std::string text;
        bool decimal = false;

        while (!atEnd()) {
            char c = current();

            if (std::isdigit(static_cast<unsigned char>(c))) {
                text += advance();
            } else if (c == '.' && !decimal &&
                       std::isdigit(static_cast<unsigned char>(peek()))) {
                decimal = true;
                text += advance();
            } else {
                break;
            }
        }

        add(tokens, TokenType::Number, text, start);
    }

    bool string(
        std::vector<Token>& tokens,
        const SourceLocation& start
    ) {
        advance();

        std::string text;

        while (!atEnd() && current() != '"') {
            char c = advance();

            if (c == '\n')
                return fail(start, "Unterminated string literal.");

            if (c == '\\') {
                if (atEnd())
                    return fail(start, "Unterminated escape sequence.");

                char escaped = advance();

                switch (escaped) {
                    case 'n': text += '\n'; break;
                    case 't': text += '\t'; break;
                    case 'r': text += '\r'; break;
                    case '\\': text += '\\'; break;
                    case '"': text += '"'; break;
                    default:
                        return fail(location(), "Unknown string escape.");
                }
            } else {
                text += c;
            }
        }

        if (atEnd())
            return fail(start, "Unterminated string literal.");

        advance();
        add(tokens, TokenType::String, text, start);
        return true;
    }
};

// ============================================================
// AST
// ============================================================

struct Expr;
struct Stmt;

using ExprPtr = std::shared_ptr<Expr>;
using StmtPtr = std::shared_ptr<Stmt>;

struct Expr {
    enum class Kind {
        Literal,
        Variable,
        Unary,
        Binary,
        Assign,
        Call,
        Member,
        Index,
        List
    };

    Kind kind = Kind::Literal;
    SourceLocation location;

    std::string text;
    double number = 0;
    bool boolean = false;

    ExprPtr left;
    ExprPtr right;

    std::vector<ExprPtr> arguments;
};

struct Stmt {
    enum class Kind {
        Block,
        Expression,
        Variable,
        Output,
        If,
        While,
        For,
        Repeat,
        Message,
        Function,
        Return
    };

    Kind kind = Kind::Block;
    SourceLocation location;

    std::string name;
    std::string declarationType;
    std::string outputChannel;

    ExprPtr expression;
    ExprPtr secondExpression;
    ExprPtr thirdExpression;

    std::vector<StmtPtr> statements;
    std::vector<StmtPtr> branches;
    std::vector<std::string> parameters;

    StmtPtr elseBranch;
    StmtPtr increment;
};

struct Program {
    std::vector<StmtPtr> statements;
};

// ============================================================
// PARSER
// ============================================================

class Parser {
public:
    Parser(
        const std::vector<Token>& tokens,
        std::vector<ScriptError>& errors
    ) : tokens(tokens), errors(errors) {}

    bool parse(Program& program) {
        program.statements.clear();

        while (!check(TokenType::EndOfFile)) {
            auto statement = declaration();

            if (!statement) return false;

            program.statements.push_back(statement);
        }

        return true;
    }

private:
    const std::vector<Token>& tokens;
    std::vector<ScriptError>& errors;
    std::size_t current = 0;

    const Token& token() const {
        return tokens[current];
    }

    const Token& previous() const {
        return tokens[current - 1];
    }

    bool check(TokenType type) const {
        return token().type == type;
    }

    bool checkWord(const std::string& word) const {
        return check(TokenType::Identifier) &&
               token().text == word;
    }

    bool match(TokenType type) {
        if (!check(type)) return false;

        if (!check(TokenType::EndOfFile))
            ++current;

        return true;
    }

    bool matchWord(const std::string& word) {
        if (!checkWord(word)) return false;

        ++current;
        return true;
    }

    bool consume(TokenType type, const std::string& message) {
        if (match(type)) return true;

        error(message);
        return false;
    }

    void error(const std::string& message) {
        errors.push_back({ token().location, message });
    }

    StmtPtr declaration() {
        if (matchWord("func") || matchWord("Func"))
            return functionDeclaration();

        return statement();
    }

    StmtPtr functionDeclaration() {
        auto result = std::make_shared<Stmt>();
        result->kind = Stmt::Kind::Function;
        result->location = previous().location;

        if (!check(TokenType::Identifier)) {
            error("Expected function name.");
            return nullptr;
        }

        result->name = token().text;
        const bool isKeyPressedHandler = result->name == "keyPressed";
        ++current;

        if (!consume(TokenType::LeftParen, "Expected '(' after function name."))
            return nullptr;

        if (isKeyPressedHandler) {
            // keyPressed declarations bind directly to a key name:
            // func keyPressed("SPACE") { ... }
            if (!check(TokenType::String)) {
                error("Expected a quoted key name in keyPressed(...), e.g. keyPressed(\"SPACE\").");
                return nullptr;
            }

            std::string key = token().text;
            std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) {
                return static_cast<char>(std::toupper(c));
            });
            result->name = "keyPressed@" + key;
            ++current;
        } else if (!check(TokenType::RightParen)) {
            do {
                if (!check(TokenType::Identifier)) {
                    error("Expected parameter name.");
                    return nullptr;
                }

                result->parameters.push_back(token().text);
                ++current;
            } while (match(TokenType::Comma));
        }

        if (!consume(TokenType::RightParen, "Expected ')' after parameters."))
            return nullptr;

        auto body = block();

        if (!body) return nullptr;

        result->statements = body->statements;
        return result;
    }

    StmtPtr block() {
        if (!consume(TokenType::LeftBrace, "Expected '{'."))
            return nullptr;

        auto result = std::make_shared<Stmt>();
        result->kind = Stmt::Kind::Block;

        while (!check(TokenType::RightBrace) &&
               !check(TokenType::EndOfFile)) {
            auto item = declaration();

            if (!item) return nullptr;

            result->statements.push_back(item);
        }

        if (!consume(TokenType::RightBrace, "Expected '}' after block."))
            return nullptr;

        return result;
    }

    StmtPtr statement() {
        if (matchWord("global") || matchWord("local") || matchWord("clou"))
            return variableDeclaration(previous().text);

        if (matchWord("if"))
            return ifStatement();

        if (matchWord("while"))
            return whileStatement();

        if (matchWord("for"))
            return forStatement();

        if (matchWord("rep"))
            return repeatStatement();

        if (matchWord("return"))
            return returnStatement();

        if (matchWord("call")) {
            auto result = std::make_shared<Stmt>();
            result->kind = Stmt::Kind::Message;
            result->location = previous().location;
            if (!check(TokenType::Identifier) && !check(TokenType::String)) {
                error("Expected a global message name after 'call'.");
                return nullptr;
            }
            result->name = token().text;
            ++current;
            if (!consume(TokenType::Semicolon, "Expected ';' after global message."))
                return nullptr;
            return result;
        }

        if (matchWord("stdout") ||
            matchWord("stdwarn") ||
            matchWord("stderr")) {
            return outputStatement(previous().text);
        }

        if (check(TokenType::LeftBrace))
            return block();

        return expressionStatement();
    }

    StmtPtr variableDeclaration(const std::string& type) {
        auto result = std::make_shared<Stmt>();
        result->kind = Stmt::Kind::Variable;
        result->declarationType = type;
        result->location = previous().location;

        if (!check(TokenType::Identifier)) {
            error("Expected variable name.");
            return nullptr;
        }

        result->name = token().text;
        ++current;

        if (!consume(TokenType::Equal, "Expected '=' after variable name."))
            return nullptr;

        result->expression = expression();

        if (!result->expression ||
            !consume(TokenType::Semicolon, "Expected ';' after declaration."))
            return nullptr;

        return result;
    }

    StmtPtr outputStatement(const std::string& channel) {
        auto result = std::make_shared<Stmt>();
        result->kind = Stmt::Kind::Output;
        result->outputChannel = channel;
        result->location = previous().location;

        if (!consume(TokenType::ShiftLeft, "Expected '<<' after output channel."))
            return nullptr;

        result->expression = expression();

        if (!result->expression ||
            !consume(TokenType::Semicolon, "Expected ';' after output."))
            return nullptr;

        return result;
    }

    StmtPtr returnStatement() {
        auto result = std::make_shared<Stmt>();
        result->kind = Stmt::Kind::Return;
        result->location = previous().location;

        if (!consume(TokenType::LeftParen, "Expected '(' after return."))
            return nullptr;

        result->expression = expression();

        if (!result->expression ||
            !consume(TokenType::RightParen, "Expected ')' after return value.") ||
            !consume(TokenType::Semicolon, "Expected ';' after return."))
            return nullptr;

        return result;
    }

    StmtPtr expressionStatement() {
        auto result = std::make_shared<Stmt>();
        result->kind = Stmt::Kind::Expression;
        result->location = token().location;
        result->expression = expression();

        if (!result->expression ||
            !consume(TokenType::Semicolon, "Expected ';' after expression."))
            return nullptr;

        return result;
    }

    StmtPtr ifStatement() {
        auto result = std::make_shared<Stmt>();
        result->kind = Stmt::Kind::If;
        result->location = previous().location;

        if (!consume(TokenType::LeftParen, "Expected '(' after if."))
            return nullptr;

        result->expression = expression();

        if (!consume(TokenType::RightParen, "Expected ')' after condition."))
            return nullptr;

        auto body = statement();

        if (!body) return nullptr;

        result->statements.push_back(body);

        while (matchWord("elif")) {
            auto branch = std::make_shared<Stmt>();
            branch->kind = Stmt::Kind::If;

            if (!consume(TokenType::LeftParen, "Expected '(' after elif."))
                return nullptr;

            branch->expression = expression();

            if (!consume(TokenType::RightParen, "Expected ')' after condition."))
                return nullptr;

            auto branchBody = statement();

            if (!branchBody) return nullptr;

            branch->statements.push_back(branchBody);
            result->branches.push_back(branch);
        }

        if (matchWord("el")) {
            result->elseBranch = statement();

            if (!result->elseBranch) return nullptr;
        }

        return result;
    }

    StmtPtr whileStatement() {
        auto result = std::make_shared<Stmt>();
        result->kind = Stmt::Kind::While;
        result->location = previous().location;

        if (!consume(TokenType::LeftParen, "Expected '(' after while."))
            return nullptr;

        result->expression = expression();

        if (!consume(TokenType::RightParen, "Expected ')' after condition."))
            return nullptr;

        auto body = statement();

        if (!body) return nullptr;

        result->statements.push_back(body);
        return result;
    }

    StmtPtr forStatement() {
        auto result = std::make_shared<Stmt>();
        result->kind = Stmt::Kind::For;
        result->location = previous().location;

        if (!consume(TokenType::LeftParen, "Expected '(' after for."))
            return nullptr;

        if (!check(TokenType::Identifier)) {
            error("Expected loop variable.");
            return nullptr;
        }

        auto init = std::make_shared<Expr>();
        init->kind = Expr::Kind::Assign;
        init->location = token().location;

        init->left = std::make_shared<Expr>();
        init->left->kind = Expr::Kind::Variable;
        init->left->text = token().text;
        init->left->location = token().location;

        ++current;

        if (!consume(TokenType::Equal, "Expected '=' in for initializer."))
            return nullptr;

        init->right = expression();
        result->expression = init;

        if (!consume(TokenType::Comma, "Expected ',' after for initializer."))
            return nullptr;

        result->secondExpression = expression();

        if (!consume(TokenType::Comma, "Expected ',' after for condition."))
            return nullptr;

        if (!check(TokenType::Identifier)) {
            error("Expected increment variable.");
            return nullptr;
        }

        std::string incrementName = token().text;
        ++current;

        bool increase = matchWord("increase");

        if (!increase && !matchWord("decrease")) {
            error("Expected 'increase' or 'decrease'.");
            return nullptr;
        }

        auto increment = std::make_shared<Expr>();
        increment->kind = Expr::Kind::Unary;
        increment->text = increase ? "++" : "--";
        increment->left = std::make_shared<Expr>();
        increment->left->kind = Expr::Kind::Variable;
        increment->left->text = incrementName;

        auto incrementStmt = std::make_shared<Stmt>();
        incrementStmt->kind = Stmt::Kind::Expression;
        incrementStmt->expression = increment;
        result->increment = incrementStmt;

        if (!consume(TokenType::RightParen, "Expected ')' after for clauses."))
            return nullptr;

        auto body = statement();

        if (!body) return nullptr;

        result->statements.push_back(body);
        return result;
    }

    StmtPtr repeatStatement() {
        auto result = std::make_shared<Stmt>();
        result->kind = Stmt::Kind::Repeat;
        result->location = previous().location;

        auto body = block();

        if (!body) return nullptr;

        result->statements.push_back(body);

        if (!matchWord("until")) {
            error("Expected 'until' after repeat block.");
            return nullptr;
        }

        if (!consume(TokenType::LeftParen, "Expected '(' after until."))
            return nullptr;

        result->expression = expression();

        if (!consume(TokenType::RightParen, "Expected ')' after until condition."))
            return nullptr;

        return result;
    }

    ExprPtr expression() {
        return assignment();
    }

    ExprPtr assignment() {
        auto expr = logicalOr();

        if (match(TokenType::Equal)) {
            auto value = assignment();

            if (!value) return nullptr;

            if (expr->kind == Expr::Kind::Variable ||
                expr->kind == Expr::Kind::Index) {
                auto result = std::make_shared<Expr>();
                result->kind = Expr::Kind::Assign;
                result->location = expr->location;
                result->left = expr;
                result->right = value;
                return result;
            }

            error("Invalid assignment target.");
            return nullptr;
        }

        return expr;
    }

    ExprPtr logicalOr() {
        auto expr = logicalAnd();

        while (match(TokenType::OrOr)) {
            Token op = previous();
            auto right = logicalAnd();

            expr = binary(expr, op, right);
        }

        return expr;
    }
    
    ExprPtr logicalAnd() {
        auto expr = equality();

        while (match(TokenType::AndAnd)) {
            Token op = previous();
            auto right = equality();

            expr = binary(expr, op, right);
        }

        return expr;
    }

    ExprPtr equality() {
        auto expr = comparison();

        while (match(TokenType::EqualEqual) ||
               match(TokenType::BangEqual)) {
            Token op = previous();
            expr = binary(expr, op, comparison());
        }

        return expr;
    }

    ExprPtr comparison() {
        auto expr = term();

        while (match(TokenType::Greater) ||
               match(TokenType::GreaterEqual) ||
               match(TokenType::Less) ||
               match(TokenType::LessEqual) ||
               checkWord("contain")) {

            Token op;
    
            if (checkWord("contain")) {
                op = token();
                ++current;
            } else {
                op = previous();
            }

            expr = binary(expr, op, term());

            if (!expr)
                return nullptr;
        }

        return expr;
    }
    ExprPtr term() {
        auto expr = factor();

        while (match(TokenType::Plus) ||
               match(TokenType::Minus) ||
               match(TokenType::DotDot)) {
            Token op = previous();
            expr = binary(expr, op, factor());
        }

        return expr;
    }

    ExprPtr factor() {
        auto expr = power();

        while (match(TokenType::Star) ||
               match(TokenType::Slash) ||
               match(TokenType::Percent)) {
            Token op = previous();
            expr = binary(expr, op, power());
        }

        return expr;
    }

    ExprPtr power() {
        auto expr = unary();

        if (match(TokenType::Caret)) {
            Token op = previous();
            expr = binary(expr, op, power());
        }

        return expr;
    }

    ExprPtr unary() {
        if (match(TokenType::Bang) ||
            match(TokenType::Minus) ||
            match(TokenType::Plus)) {
            Token op = previous();

            auto result = std::make_shared<Expr>();
            result->kind = Expr::Kind::Unary;
            result->text = op.text;
            result->location = op.location;
            result->left = unary();

            return result;
        }

        return postfix();
    }

    ExprPtr postfix() {
        auto expr = primary();

        if (!expr) return nullptr;

        while (true) {
            if (match(TokenType::LeftParen)) {
                auto call = std::make_shared<Expr>();
                call->kind = Expr::Kind::Call;
                call->location = expr->location;
                call->left = expr;

                if (!check(TokenType::RightParen)) {
                    do {
                        call->arguments.push_back(expression());
                    } while (match(TokenType::Comma));
                }

                if (!consume(TokenType::RightParen, "Expected ')' after arguments."))
                    return nullptr;

                expr = call;
            } else if (match(TokenType::Dot) || match(TokenType::Colon)) {
                if (!check(TokenType::Identifier)) {
                    error("Expected member name.");
                    return nullptr;
                }

                auto member = std::make_shared<Expr>();
                member->kind = Expr::Kind::Member;
                member->location = previous().location;
                member->left = expr;
                member->text = token().text;
                ++current;

                expr = member;
            } else if (match(TokenType::LeftBracket)) {
                auto index = std::make_shared<Expr>();
                index->kind = Expr::Kind::Index;
                index->left = expr;
                index->right = expression();

                if (!consume(TokenType::RightBracket, "Expected ']'."))
                    return nullptr;

                expr = index;
            } else {
                break;
            }
        }

        return expr;
    }

    ExprPtr primary() {
        Token t = token();

        if (match(TokenType::Number)) {
            auto result = std::make_shared<Expr>();
            result->kind = Expr::Kind::Literal;
            result->location = t.location;
            result->number = std::stod(t.text);
            return result;
        }

        if (match(TokenType::String)) {
            auto result = std::make_shared<Expr>();
            result->kind = Expr::Kind::Literal;
            result->location = t.location;
            result->text = t.text;
            result->number = std::numeric_limits<double>::quiet_NaN();
            return result;
        }

        if (matchWord("true") || matchWord("false") || matchWord("nil")) {
            auto result = std::make_shared<Expr>();
            result->kind = Expr::Kind::Literal;
            result->location = previous().location;
            result->text = previous().text;
            return result;
        }

        if (match(TokenType::Identifier)) {
            auto result = std::make_shared<Expr>();
            result->kind = Expr::Kind::Variable;
            result->location = t.location;
            result->text = t.text;
            return result;
        }

        if (match(TokenType::LeftParen)) {
            auto result = expression();

            if (!consume(TokenType::RightParen, "Expected ')' after expression."))
                return nullptr;

            return result;
        }

        if (match(TokenType::LeftBracket)) {
            auto result = std::make_shared<Expr>();
            result->kind = Expr::Kind::List;
            result->location = t.location;

            if (!check(TokenType::RightBracket)) {
                do {
                    result->arguments.push_back(expression());
                } while (match(TokenType::Comma));
            }

            if (!consume(TokenType::RightBracket, "Expected ']' after list."))
                return nullptr;

            return result;
        }

        error("Expected an expression.");
        return nullptr;
    }

    ExprPtr binary(ExprPtr left, const Token& op, ExprPtr right) {
        if (!left || !right) return nullptr;

        auto result = std::make_shared<Expr>();
        result->kind = Expr::Kind::Binary;
        result->location = op.location;
        result->text = op.text;
        result->left = left;
        result->right = right;
        return result;
    }
};

// ============================================================
// RUNTIME VALUES AND ENVIRONMENTS
// ============================================================

struct ListValue;
using ListPtr = std::shared_ptr<ListValue>;
struct HostReference { std::string path; };

using ValueData = std::variant<
    std::monostate,
    double,
    std::string,
    bool,
    ListPtr,
    HostReference
>;

struct Value {
    ValueData data;

    Value() = default;
    Value(double v) : data(v) {}
    Value(const std::string& v) : data(v) {}
    Value(const char* v) : data(std::string(v)) {}
    Value(bool v) : data(v) {}
    Value(ListPtr v) : data(v) {}
    Value(HostReference v) : data(std::move(v)) {}
};

struct ListValue {
    std::vector<Value> values;
};

std::string valueString(const Value& value) {
    if (std::holds_alternative<std::monostate>(value.data))
        return "nil";

    if (auto p = std::get_if<double>(&value.data)) {
        std::ostringstream out;
        out << *p;
        return out.str();
    }

    if (auto p = std::get_if<std::string>(&value.data))
        return *p;

    if (auto p = std::get_if<bool>(&value.data))
        return *p ? "true" : "false";
    if (auto p = std::get_if<HostReference>(&value.data))
        return p->path;
    return "[list]";
}

double numberValue(const Value& value) {
    if (auto p = std::get_if<double>(&value.data))
        return *p;

    throw std::runtime_error("Expected a number.");
}

bool truthy(const Value& value) {
    if (std::holds_alternative<std::monostate>(value.data))
        return false;

    if (auto p = std::get_if<bool>(&value.data))
        return *p;

    if (auto p = std::get_if<double>(&value.data))
        return *p != 0.0;

    if (auto p = std::get_if<std::string>(&value.data))
        return !p->empty();

    return true;
}

bool equalValues(const Value& a, const Value& b) {
    if (a.data.index() != b.data.index())
        return false;

    if (std::holds_alternative<std::monostate>(a.data))
        return true;

    if (auto p = std::get_if<double>(&a.data))
        return *p == std::get<double>(b.data);

    if (auto p = std::get_if<std::string>(&a.data))
        return *p == std::get<std::string>(b.data);

    if (auto p = std::get_if<bool>(&a.data))
        return *p == std::get<bool>(b.data);
    if (auto p = std::get_if<ListPtr>(&a.data))
        return *p == std::get<ListPtr>(b.data);
    if (auto p = std::get_if<HostReference>(&a.data))
        return p->path == std::get<HostReference>(b.data).path;
    return false;
}

struct Environment {
    std::shared_ptr<Environment> parent;
    std::unordered_map<std::string, Value> values;

    explicit Environment(std::shared_ptr<Environment> parent = nullptr)
        : parent(std::move(parent)) {}

    bool contains(const std::string& name) const {
        if (values.count(name)) return true;
        return parent && parent->contains(name);
    }

    Value get(const std::string& name) const {
        auto it = values.find(name);

        if (it != values.end())
            return it->second;

        if (parent)
            return parent->get(name);

        throw std::runtime_error("Undefined variable '" + name + "'.");
    }

    void define(const std::string& name, Value value) {
        values[name] = std::move(value);
    }

    bool assign(const std::string& name, Value value) {
        auto it = values.find(name);

        if (it != values.end()) {
            it->second = std::move(value);
            return true;
        }

        if (parent)
            return parent->assign(name, std::move(value));

        return false;
    }
};

struct FunctionData {
    std::vector<std::string> parameters;
    std::vector<StmtPtr> body;
};

struct ReturnSignal {
    Value value;
};

class Interpreter {
public:
    Interpreter(
        std::vector<ScriptError>& errors,
        std::unordered_map<std::string, Value>& persistent,
        ScriptHost* host
    ) : errors(errors),
        globals(std::make_shared<Environment>()),
        persistent(persistent),
        host(host),
        random(std::random_device{}()) {

        for (const auto& item : persistent)
            globals->define(item.first, item.second);
    }

    bool run(const Program& program) {
        try {
            // Register every function before executing any script code.
            for (const auto& statement : program.statements) {
                if (statement->kind == Stmt::Kind::Function) {
                    auto& overloads = functions[statement->name];

                    // onCall is an event subscription, not an ordinary
                    // function declaration. A script may subscribe to
                    // multiple global messages using the same function name:
                    // func onCall(gameStarted) { ... }
                    // func onCall(enemyReady) { ... }
                    if (statement->name != "onCall" && !overloads.empty()) {
                        throw std::runtime_error(
                            "Function '" + statement->name +
                            "' is already declared."
                        );
                    }

                    overloads.push_back({
                        statement->parameters,
                        statement->statements
                    });
                }
            }

            // Execute top-level declarations after registering functions.
            for (const auto& statement : program.statements) {
                if (statement->kind != Stmt::Kind::Function)
                    execute(statement, globals);
            }

            auto main = functions.find("main");

            // Object scripts do not require a main() function.
            if (main == functions.end())
                return true;

            if (main->second.empty() || !main->second.front().parameters.empty())
                throw std::runtime_error("main() cannot have parameters.");

            callFunction("main", {});

            return true;
        } catch (const std::exception& e) {
            errors.push_back({
                { filename, 1, 1 },
                e.what()
            });

            return false;
        }
    }

    void setFilename(const std::string& file) {
        filename = file;
    }

    bool hasFunction(const std::string& name) const {
        auto found = functions.find(name);
        return found != functions.end() && !found->second.empty();
    }

    bool invokeFunction(const std::string& name, const std::vector<Value>& args) {
        try {
            callFunction(name, args);
            return true;
        } catch (const std::exception& e) {
            errors.push_back({ { filename, 1, 1 }, e.what() });
            return false;
        }
    }

private:
    std::vector<ScriptError>& errors;
    std::shared_ptr<Environment> globals;
    std::unordered_map<std::string, Value>& persistent;
    ScriptHost* host = nullptr;
    std::unordered_map<std::string, std::vector<FunctionData>> functions;
    std::mt19937 random;
    std::string filename;

    std::size_t loopIterations = 0;
    static constexpr std::size_t MAX_LOOP_ITERATIONS = 1000000;

    void checkLoopLimit() {
        if (++loopIterations > MAX_LOOP_ITERATIONS)
            throw std::runtime_error("Loop iteration limit exceeded.");
    }

    Value evaluate(const ExprPtr& expr, const std::shared_ptr<Environment>& env) {
        if (!expr)
            throw std::runtime_error("Invalid expression.");

        switch (expr->kind) {
            case Expr::Kind::Literal:
                if (std::isnan(expr->number))
                    return Value(expr->text);

                if (expr->text == "true") return Value(true);
                if (expr->text == "false") return Value(false);
                if (expr->text == "nil") return Value();

                return Value(expr->number);

            case Expr::Kind::Variable:
                if (expr->text == "Sao" || expr->text == "obj")
                    return Value(HostReference{expr->text});
                return env->get(expr->text);

            case Expr::Kind::List: {
                auto list = std::make_shared<ListValue>();

                for (const auto& item : expr->arguments)
                    list->values.push_back(evaluate(item, env));

                return Value(list);
            }

            case Expr::Kind::Unary: {
                if (expr->text == "++" || expr->text == "--") {
                    if (expr->left->kind != Expr::Kind::Variable)
                        throw std::runtime_error("Invalid loop increment target.");

                    std::string name = expr->left->text;
                    double value = numberValue(env->get(name));
                    value += expr->text == "++" ? 1 : -1;

                    if (!env->assign(name, Value(value)))
                        throw std::runtime_error("Undefined increment variable.");

                    return Value(value);
                }

                Value value = evaluate(expr->left, env);

                if (expr->text == "!") return Value(!truthy(value));
                if (expr->text == "-") return Value(-numberValue(value));
                if (expr->text == "+") return Value(numberValue(value));

                break;
            }

            case Expr::Kind::Assign: {
                Value value = evaluate(expr->right, env);

                if (expr->left->kind == Expr::Kind::Variable) {
                    const std::string& name = expr->left->text;

                    if (!env->assign(name, value))
                        throw std::runtime_error(
                            "Undefined variable '" + name + "'."
                        );

                    auto stored = persistent.find(name);

                    if (stored != persistent.end())
                        stored->second = value;

                    return value;
                }

                if (expr->left->kind == Expr::Kind::Index) {
                    Value object = evaluate(expr->left->left, env);
                    Value index = evaluate(expr->left->right, env);

                    auto list = std::get_if<ListPtr>(&object.data);

                    if (!list || !*list)
                        throw std::runtime_error("Index assignment requires a list.");

                    int i = static_cast<int>(numberValue(index));

                    if (i < 0 || static_cast<std::size_t>(i) >= (*list)->values.size())
                        throw std::runtime_error("List index out of range.");

                    (*list)->values[static_cast<std::size_t>(i)] = value;
                    return value;
                }

                throw std::runtime_error("Invalid assignment target.");
            }

            case Expr::Kind::Binary:
                return binary(expr, env);

            case Expr::Kind::Member: {
                Value object = evaluate(expr->left, env);
                if (auto hostRef = std::get_if<HostReference>(&object.data)) {
                    const std::string path = hostRef->path + "." + expr->text;
                    if (path == "Sao.sceneTimer")
                        return Value(host && host->sceneTimer ? host->sceneTimer() : 0.0);
                    if (path == "Sao.Exit") {
                        if (host && host->requestExit) host->requestExit();
                        return Value();
                    }
                    return Value(HostReference{path});
                }
                if (auto list = std::get_if<ListPtr>(&object.data)) {
                    if (expr->text == "length")
                        return Value(static_cast<double>((*list)->values.size()));
                }
                throw std::runtime_error("Unknown member '" + expr->text + "'.");
            }

            case Expr::Kind::Index: {
                Value object = evaluate(expr->left, env);
                Value index = evaluate(expr->right, env);

                int i = static_cast<int>(numberValue(index));

                if (auto list = std::get_if<ListPtr>(&object.data)) {
                    if (i < 0 || static_cast<std::size_t>(i) >= (*list)->values.size())
                        throw std::runtime_error("List index out of range.");

                    return (*list)->values[static_cast<std::size_t>(i)];
                }

                if (auto str = std::get_if<std::string>(&object.data)) {
                    if (i < 0 || static_cast<std::size_t>(i) >= str->size())
                        throw std::runtime_error("String index out of range.");

                    return Value(std::string(1, (*str)[static_cast<std::size_t>(i)]));
                }

                throw std::runtime_error("Value cannot be indexed.");
            }

            case Expr::Kind::Call:
                return call(expr, env);
        }

        throw std::runtime_error("Unsupported expression.");
    }

    Value binary(
        const ExprPtr& expr,
        const std::shared_ptr<Environment>& env
    ) {
        Value left = evaluate(expr->left, env);

        if (expr->text == "&&")
            return Value(truthy(left) && truthy(evaluate(expr->right, env)));

        if (expr->text == "||")
            return Value(truthy(left) || truthy(evaluate(expr->right, env)));

        Value right = evaluate(expr->right, env);

        if (expr->text == "..")
            return Value(valueString(left) + valueString(right));

        if (expr->text == "==")
            return Value(equalValues(left, right));

        if (expr->text == "!=")
            return Value(!equalValues(left, right));

        if (expr->text == "contain") {
            if (auto str = std::get_if<std::string>(&left.data))
                return Value(str->find(valueString(right)) != std::string::npos);

            if (auto list = std::get_if<ListPtr>(&left.data)) {
                for (const auto& item : (*list)->values)
                    if (equalValues(item, right)) return Value(true);

                return Value(false);
            }

            throw std::runtime_error("contain requires a string or list.");
        }

        double a = numberValue(left);
        double b = numberValue(right);

        if (expr->text == "+") return Value(a + b);
        if (expr->text == "-") return Value(a - b);
        if (expr->text == "*") return Value(a * b);

        if (expr->text == "/") {
            if (b == 0) throw std::runtime_error("Division by zero.");
            return Value(a / b);
        }

        if (expr->text == "%") {
            if (b == 0) throw std::runtime_error("Modulo by zero.");
            return Value(std::fmod(a, b));
        }

        if (expr->text == "^")
            return Value(std::pow(a, b));

        if (expr->text == ">") return Value(a > b);
        if (expr->text == "<") return Value(a < b);
        if (expr->text == ">=") return Value(a >= b);
        if (expr->text == "<=") return Value(a <= b);

        throw std::runtime_error("Unknown operator '" + expr->text + "'.");
    }

    Value call(
        const ExprPtr& expr,
        const std::shared_ptr<Environment>& env
    ) {
        // Project-level host calls. Scene names may be bare identifiers or strings.
        auto hostString = [&](const ExprPtr& arg) -> std::string {
            if (arg && arg->kind == Expr::Kind::Variable) return arg->text;
            return valueString(evaluate(arg, env));
        };
        if (host && expr->left->kind == Expr::Kind::Member) {
            const auto member = expr->left;
            if (member->left && member->left->kind == Expr::Kind::Variable &&
                member->left->text == "Sao") {
                const std::string action = member->text;
                if (action == "changeScene" || action == "pauseTo") {
                    if (expr->arguments.size() != 1) throw std::runtime_error(action + " expects one scene name.");
                    const auto scene = hostString(expr->arguments[0]);
                    if (action == "changeScene" && host->changeScene) host->changeScene(scene);
                    if (action == "pauseTo" && host->pauseTo) host->pauseTo(scene);
                    return Value();
                }
                if (action == "prevScene") {
                    if (!expr->arguments.empty()) throw std::runtime_error("prevScene expects no arguments.");
                    if (host->prevScene) host->prevScene();
                    return Value();
                }
                if (action == "broadcast") {
                    if (expr->arguments.size() != 1) throw std::runtime_error("broadcast expects one message.");
                    if (host->broadcast) host->broadcast(hostString(expr->arguments[0]));
                    return Value();
                }
            }
            if (member->left && member->left->kind == Expr::Kind::Member &&
                member->left->left && member->left->left->kind == Expr::Kind::Variable &&
                member->left->left->text == "Sao" && member->text == "clone") {
                if (!expr->arguments.empty()) throw std::runtime_error("clone expects no arguments.");
                if (host->cloneObject) host->cloneObject(member->left->text);
                return Value();
            }
            if (member->left && member->left->kind == Expr::Kind::Variable &&
                member->left->text == "obj" && member->text == "destroy") {
                if (!expr->arguments.empty()) throw std::runtime_error("destroy expects no arguments.");
                if (host->destroyCurrentObject) host->destroyCurrentObject();
                return Value();
            }
            if (member->left && member->left->kind == Expr::Kind::Member &&
                member->left->left && member->left->left->kind == Expr::Kind::Variable &&
                member->left->left->text == "Sao" && member->left->text == "sceneTimer" &&
                member->text == "reset") {
                if (!expr->arguments.empty()) throw std::runtime_error("sceneTimer.reset expects no arguments.");
                if (host->resetSceneTimer) host->resetSceneTimer();
                return Value();
            }
        }
        std::vector<Value> args;
        for (const auto& arg : expr->arguments) args.push_back(evaluate(arg, env));

        if (expr->left->kind == Expr::Kind::Variable) {
            return callFunction(expr->left->text, args);
        }

        if (expr->left->kind == Expr::Kind::Member) {
            auto member = expr->left;
            std::string name = member->text;

            if (member->left->kind == Expr::Kind::Variable) {
                std::string owner = member->left->text;

                if (owner == "math")
                    return mathFunction(name, args);

                if (owner == "getIndex" || owner == "getLen")
                    throw std::runtime_error("Invalid built-in call.");

                if (owner == "add" || owner == "del" ||
                    owner == "ins" || owner == "replace") {
                    return listOperation(owner, name, args, env);
                }
            }

            Value object = evaluate(member->left, env);

            if (auto list = std::get_if<ListPtr>(&object.data)) {
                if (name == "clear") {
                    requireArgs(name, args, 0);
                    (*list)->values.clear();
                    return Value();
                }

                if (name == "find") {
                    requireArgs(name, args, 1);

                    for (std::size_t i = 0; i < (*list)->values.size(); ++i) {
                        if (equalValues((*list)->values[i], args[0]))
                            return Value(static_cast<double>(i));
                    }

                    return Value(-1.0);
                }

                if (name == "contain") {
                    requireArgs(name, args, 1);

                    for (const auto& item : (*list)->values)
                        if (equalValues(item, args[0])) return Value(true);

                    return Value(false);
                }
            }
        }

        throw std::runtime_error("Invalid function call.");
    }

    void requireArgs(
        const std::string& name,
        const std::vector<Value>& args,
        std::size_t count
    ) {
        if (args.size() != count)
            throw std::runtime_error(
                name + " expects " + std::to_string(count) + " argument(s)."
            );
    }

    Value listOperation(
        const std::string& operation,
        const std::string& listName,
        const std::vector<Value>& args,
        const std::shared_ptr<Environment>& env
    ) {
        auto value = env->get(listName);
        auto list = std::get_if<ListPtr>(&value.data);

        if (!list || !*list)
            throw std::runtime_error("'" + listName + "' is not a list.");

        auto& values = (*list)->values;

        if (operation == "add") {
            requireArgs(operation, args, 1);
            values.push_back(args[0]);
            return Value();
        }

        if (operation == "del") {
            requireArgs(operation, args, 1);
            int i = static_cast<int>(numberValue(args[0]));

            if (i < 0 || static_cast<std::size_t>(i) >= values.size())
                throw std::runtime_error("List index out of range.");

            values.erase(values.begin() + i);
            return Value();
        }

        if (operation == "ins") {
            requireArgs(operation, args, 2);
            int i = static_cast<int>(numberValue(args[0]));

            if (i < 0 || static_cast<std::size_t>(i) > values.size())
                throw std::runtime_error("List insertion index out of range.");

            values.insert(values.begin() + i, args[1]);
            return Value();
        }

        if (operation == "replace") {
            requireArgs(operation, args, 2);
            int i = static_cast<int>(numberValue(args[0]));

            if (i < 0 || static_cast<std::size_t>(i) >= values.size())
                throw std::runtime_error("List index out of range.");

            values[static_cast<std::size_t>(i)] = args[1];
            return Value();
        }

        throw std::runtime_error("Unknown list operation.");
    }

    Value mathFunction(
        const std::string& name,
        const std::vector<Value>& args
    ) {
        if (name == "random") {
            requireArgs(name, args, 2);

            int minimum = static_cast<int>(numberValue(args[0]));
            int maximum = static_cast<int>(numberValue(args[1]));

            if (minimum > maximum)
                throw std::runtime_error(
                    "math.random minimum cannot exceed maximum."
                );
    
            std::uniform_int_distribution<int> distribution(
                minimum,
                maximum
            );

            return Value(static_cast<double>(distribution(random)));
        }

        if (name == "randomFloat") {
            requireArgs(name, args, 2);

            double minimum = numberValue(args[0]);
            double maximum = numberValue(args[1]);

            if (minimum > maximum)
                throw std::runtime_error(
                    "math.randomFloat minimum cannot exceed maximum."
                );

            std::uniform_real_distribution<double> distribution(
                minimum,
                maximum
            );

            return Value(distribution(random));
        }

        requireArgs(name, args, 1);

        double x = numberValue(args[0]);

        if (name == "abs") return Value(std::abs(x));
        if (name == "floor") return Value(std::floor(x));
        if (name == "ceil") return Value(std::ceil(x));
        if (name == "rnd") return Value(std::round(x));
        if (name == "sqrt") return Value(std::sqrt(x));
        if (name == "sin") return Value(std::sin(x));
        if (name == "cos") return Value(std::cos(x));
        if (name == "tan") return Value(std::tan(x));
        if (name == "asin") return Value(std::asin(x));
        if (name == "acos") return Value(std::acos(x));
        if (name == "atan") return Value(std::atan(x));
        if (name == "ln") return Value(std::log(x));
        if (name == "log") return Value(std::log10(x));
        if (name == "e") return Value(std::exp(x));

        throw std::runtime_error(
            "Unknown mathematical function '" + name + "'."
        );
    }

    Value callFunction(
        const std::string& name,
        const std::vector<Value>& args
    ) {
        auto found = functions.find(name);

        if (found == functions.end()) {
            if (name == "getLen") {
                requireArgs(name, args, 1);

                if (auto str = std::get_if<std::string>(&args[0].data))
                    return Value(static_cast<double>(str->size()));

                if (auto list = std::get_if<ListPtr>(&args[0].data))
                    return Value(static_cast<double>((*list)->values.size()));

                throw std::runtime_error("getLen expects a string or list.");
            }

            if (name == "getIndex") {
                requireArgs(name, args, 2);

                auto str = std::get_if<std::string>(&args[1].data);
                int index = static_cast<int>(numberValue(args[0]));

                if (!str)
                    throw std::runtime_error("getIndex expects a string.");

                if (index < 0 || static_cast<std::size_t>(index) >= str->size())
                    throw std::runtime_error("String index out of range.");

                return Value(std::string(1, (*str)[static_cast<std::size_t>(index)]));
            }

            if (name == "rnd" || name == "abs" || name == "floor" ||
                name == "ceil" || name == "sqrt" || name == "sin" ||
                name == "cos" || name == "tan" || name == "asin" ||
                name == "acos" || name == "atan" || name == "ln" ||
                name == "log" || name == "e") {
                return mathFunction(name, args);
            }

            throw std::runtime_error("Undefined function '" + name + "'.");
        }

        const FunctionData* selected = nullptr;

        if (name == "onCall") {
            // The single identifier in onCall(messageName) is the message
            // subscription name. Match it against the broadcast payload.
            if (args.size() != 1) return Value();
            const auto* message = std::get_if<std::string>(&args[0].data);
            if (!message) return Value();

            for (const auto& candidate : found->second) {
                if (candidate.parameters.size() == 1 &&
                    candidate.parameters.front() == *message) {
                    selected = &candidate;
                    break;
                }
            }

            // No subscription for this message is a normal event no-op.
            if (!selected) return Value();
        } else {
            if (found->second.empty())
                throw std::runtime_error("Function '" + name + "' is not defined.");
            selected = &found->second.front();
        }

        const FunctionData& function = *selected;

        if (args.size() != function.parameters.size())
            throw std::runtime_error(
                "Function '" + name + "' received the wrong number of arguments."
            );

        auto local = std::make_shared<Environment>(globals);

        // onCall's declaration identifier is its message filter, not a local
        // variable parameter. Other functions retain normal parameter binding.
        if (name != "onCall") {
            for (std::size_t i = 0; i < args.size(); ++i)
                local->define(function.parameters[i], args[i]);
        }

        try {
            executeStatements(function.body, local);
        } catch (const ReturnSignal& signal) {
            return signal.value;
        }

        return Value();
    }

    void executeStatements(
        const std::vector<StmtPtr>& statements,
        const std::shared_ptr<Environment>& env
    ) {
        for (const auto& statement : statements)
            execute(statement, env);
    }

    void execute(
        const StmtPtr& statement,
        const std::shared_ptr<Environment>& env
    ) {
        switch (statement->kind) {
            case Stmt::Kind::Block: {
                auto scope = std::make_shared<Environment>(env);
                executeStatements(statement->statements, scope);
                break;
            }

            case Stmt::Kind::Variable: {
                Value value = evaluate(statement->expression, env);

                if (statement->declarationType == "global") {
                    globals->define(statement->name, value);
                } else if (statement->declarationType == "clou") {
                    persistent[statement->name] = value;
                    globals->define(statement->name, value);
                } else {
                    env->define(statement->name, value);
                }

                break;
            }

            case Stmt::Kind::Expression:
                evaluate(statement->expression, env);
                break;

            case Stmt::Kind::Message:
                if (!host || !host->broadcast)
                    throw std::runtime_error("Global messages require an active project runtime.");
                host->broadcast(statement->name);
                break;

            case Stmt::Kind::Output: {
                Value value = evaluate(statement->expression, env);
                std::string text = valueString(value);

                if (statement->outputChannel == "stdout")
                    std::cout << text << '\n';
                else if (statement->outputChannel == "stdwarn")
                    std::cerr << "Warning: " << text << '\n';
                else
                    std::cerr << "Error: " << text << '\n';

                break;
            }

            case Stmt::Kind::Return:
                throw ReturnSignal{ evaluate(statement->expression, env) };

            case Stmt::Kind::If:
                if (truthy(evaluate(statement->expression, env))) {
                    execute(statement->statements[0], env);
                    break;
                }

                for (const auto& branch : statement->branches) {
                    if (truthy(evaluate(branch->expression, env))) {
                        execute(branch->statements[0], env);
                        return;
                    }
                }

                if (statement->elseBranch)
                    execute(statement->elseBranch, env);

                break;

            case Stmt::Kind::While:
                while (truthy(evaluate(statement->expression, env))) {
                    checkLoopLimit();
                    execute(statement->statements[0], env);
                }
                break;

            case Stmt::Kind::For: {
                auto loopEnv = std::make_shared<Environment>(env);

                const auto& initializer = statement->expression;

                if (!initializer ||
                    initializer->kind != Expr::Kind::Assign ||
                    !initializer->left ||
                    initializer->left->kind != Expr::Kind::Variable) {
                    throw std::runtime_error("Invalid for loop initializer.");
                }

                const std::string& variableName = initializer->left->text;
                Value initialValue = evaluate(initializer->right, loopEnv);

                loopEnv->define(variableName, initialValue);

                while (truthy(evaluate(statement->secondExpression, loopEnv))) {
                    checkLoopLimit();

                    execute(statement->statements[0], loopEnv);
                    execute(statement->increment, loopEnv);
                }

                break;
            }

            case Stmt::Kind::Repeat:
                do {
                    checkLoopLimit();
                    execute(statement->statements[0], env);
                } while (!truthy(evaluate(statement->expression, env)));
                break;

            case Stmt::Kind::Function:
                break;
        }
    }
};

} // namespace

// ============================================================
// PUBLIC SCRIPT ENGINE
// ============================================================

struct ScriptEngine::RuntimeData {
    std::unordered_map<std::string, Value> persistent;
    ScriptHost host;
    std::vector<ScriptError> errors;
    Program program;
    std::unique_ptr<Interpreter> interpreter;
    bool loaded = false;
    bool ran = false;
};

ScriptEngine::ScriptEngine()
    : runtime(std::make_unique<RuntimeData>()) {}

ScriptEngine::~ScriptEngine() = default;

void ScriptEngine::reset() {
    runtime->interpreter.reset();
    runtime->program.statements.clear();
    runtime->errors.clear();
    runtime->loaded = false;
    runtime->ran = false;
}

bool ScriptEngine::loadFile(
    const std::filesystem::path& file,
    std::vector<ScriptError>& errors
) {
    reset();
    std::ifstream input(file, std::ios::binary);
    if (!input) {
        runtime->errors.push_back({ { file.string(), 1, 1 },
            "Could not open SXScript file." });
        errors = runtime->errors;
        return false;
    }

    std::ostringstream contents;
    contents << input.rdbuf();
    if (input.bad()) {
        runtime->errors.push_back({ { file.string(), 1, 1 },
            "Failed to read SXScript file." });
        errors = runtime->errors;
        return false;
    }

    const std::string source = contents.str();
    const std::string filename = file.string();
    std::vector<Token> tokens;
    Lexer lexer(source, filename);
    if (!lexer.tokenize(tokens, runtime->errors)) {
        errors = runtime->errors;
        return false;
    }

    Parser parser(tokens, runtime->errors);
    if (!parser.parse(runtime->program)) {
        errors = runtime->errors;
        return false;
    }

    runtime->interpreter = std::make_unique<Interpreter>(
        runtime->errors, runtime->persistent, &runtime->host);
    runtime->interpreter->setFilename(filename);
    runtime->loaded = true;
    errors.clear();
    return true;
}

bool ScriptEngine::run(std::vector<ScriptError>& errors) {
    if (!runtime->loaded || !runtime->interpreter) {
        errors = { { { "<runtime>", 1, 1 }, "No SXScript file is loaded." } };
        return false;
    }
    if (runtime->ran) {
        errors.clear();
        return true;
    }
    const bool ok = runtime->interpreter->run(runtime->program);
    runtime->ran = ok;
    errors = runtime->errors;
    return ok;
}

bool ScriptEngine::invokeFunction(
    const std::string& name,
    const std::vector<ScriptArgument>& arguments,
    std::vector<ScriptError>& errors
) {
    if (!runtime->interpreter || !runtime->ran) {
        errors = { { { "<runtime>", 1, 1 },
            "SXScript session has not been started." } };
        return false;
    }

    std::vector<Value> values;
    values.reserve(arguments.size());
    for (const auto& argument : arguments) {
        if (std::holds_alternative<std::monostate>(argument)) values.emplace_back();
        else if (auto value = std::get_if<double>(&argument)) values.emplace_back(*value);
        else if (auto value = std::get_if<std::string>(&argument)) values.emplace_back(*value);
        else if (auto value = std::get_if<bool>(&argument)) values.emplace_back(*value);
    }

    const bool ok = runtime->interpreter->invokeFunction(name, values);
    errors = runtime->errors;
    return ok;
}

bool ScriptEngine::hasFunction(const std::string& name) const {
    return runtime->interpreter && runtime->interpreter->hasFunction(name);
}

void ScriptEngine::setHost(ScriptHost host) {
    runtime->host = std::move(host);
}

bool ScriptEngine::executeFile(
    const std::filesystem::path& file,
    std::vector<ScriptError>& errors
) {
    if (!loadFile(file, errors)) return false;
    return run(errors);
}

} // namespace Sao
