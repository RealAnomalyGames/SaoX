
#pragma once

#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <optional>
#include <cstddef>

namespace Sao {

enum class SXTokenType {
    Identifier,
    String,
    Number,

    LeftParen,
    RightParen,
    LeftBrace,
    RightBrace,
    Comma,
    Dot,
    Colon,
    Semicolon,

    Plus,
    Minus,
    Equal,
    PlusEqual,

    EndOfFile
};

struct SXToken {
    SXTokenType type;
    std::string value;
    std::size_t line = 1;
    std::size_t column = 1;
};

struct SXError {
    std::string message;
    std::size_t line = 1;
    std::size_t column = 1;
};

class SXLexer {
public:
    explicit SXLexer(const std::string& source);

    bool tokenize(
        std::vector<SXToken>& tokens,
        SXError& error
    );

private:
    const std::string& source;

    std::size_t position = 0;
    std::size_t line = 1;
    std::size_t column = 1;

    char current() const;
    char peek(std::size_t offset = 1) const;

    void advance();
    void skipWhitespace();

    bool readIdentifier(std::vector<SXToken>& tokens);
    bool readNumber(std::vector<SXToken>& tokens);
    bool readString(
        std::vector<SXToken>& tokens,
        SXError& error
    );
};

struct SXStatement {
    std::vector<SXToken> tokens;
    std::size_t line = 1;
};

struct SXCallback {
    std::string name;
    std::string objectName;
    std::vector<SXStatement> statements;
    std::size_t line = 1;
};

class SXParser {
public:
    explicit SXParser(const std::vector<SXToken>& tokens);

    bool parse(
        std::vector<SXCallback>& callbacks,
        SXError& error
    );

private:
    const std::vector<SXToken>& tokens;

    std::size_t position = 0;

    const SXToken& current() const;
    const SXToken& previous() const;

    bool match(SXTokenType type);
    bool consume(
        SXTokenType type,
        const std::string& message,
        SXError& error
    );

    bool parseCallback(
        SXCallback& callback,
        SXError& error
    );

    bool parseCallbackBody(
        SXCallback& callback,
        SXError& error
    );
};

class SXLanguage {
public:
    struct Host {
        std::function<void(const std::string&)> showMessage;
        std::function<void()> exitGame;
        std::function<void(const std::string&)> changeScene;
        std::function<void(int)> sleepFrames;
    };

    bool loadFile(const std::string& path);

    bool loadSource(const std::string& source);

    bool execute();

    void setHost(Host host);

    const std::vector<SXCallback>& callbacks() const;

    const std::optional<std::string>& currentMessage() const;

    const SXError& error() const;

    bool exitRequested() const;

    void clearMessage();

private:
    std::vector<SXCallback> parsedCallbacks;

    Host host;

    SXError lastError;

    std::optional<std::string> message;

    bool shouldExit = false;

    bool executeStatement(const SXStatement& statement);

    bool executeMessage(const SXStatement& statement);
    bool executeExit(const SXStatement& statement);
    bool executeSceneChange(const SXStatement& statement);
    bool executeSleep(const SXStatement& statement);

    bool reportError(
        const std::string& message,
        std::size_t line,
        std::size_t column = 1
    );

    static std::string tokensToString(
        const std::vector<SXToken>& tokens,
        std::size_t start,
        std::size_t end
    );
};

}
