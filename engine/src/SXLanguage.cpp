#include "sao/SXLanguage.hpp"

#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

namespace Sao {

namespace {

struct CharacterReader {
    const std::string& source;
    std::size_t position = 0;
    std::size_t line = 1;

    bool finished() const {
        return position >= source.size();
    }

    char peek() const {
        if (finished()) return '\0';
        return source[position];
    }

    char get() {
        if (finished()) return '\0';

        char c = source[position++];

        if (c == '\n') {
            ++line;
        }

        return c;
    }

    void skipWhitespace() {
        while (!finished()) {
            if (std::isspace(
                static_cast<unsigned char>(peek())
            )) {
                get();
                continue;
            }

            if (peek() == '/' &&
                position + 1 < source.size() &&
                source[position + 1] == '/') {

                while (!finished() && get() != '\n') {}
                continue;
            }

            break;
        }
    }

    bool consume(char expected) {
        skipWhitespace();

        if (peek() != expected) {
            return false;
        }

        get();
        return true;
    }

    bool consumeWord(const std::string& word) {
        skipWhitespace();

        if (source.compare(position, word.size(), word) != 0) {
            return false;
        }

        std::size_t end = position + word.size();

        if (end < source.size()) {
            char next = source[end];

            if (std::isalnum(
                static_cast<unsigned char>(next)
            ) || next == '_') {
                return false;
            }
        }

        position = end;
        return true;
    }

    bool readString(std::string& result) {
        skipWhitespace();

        if (get() != '"') {
            return false;
        }

        result.clear();

        while (!finished()) {
            char c = get();

            if (c == '"') {
                return true;
            }

            if (c == '\\') {
                if (finished()) return false;

                char escaped = get();

                switch (escaped) {
                    case 'n': result += '\n'; break;
                    case 't': result += '\t'; break;
                    case '"': result += '"'; break;
                    case '\\': result += '\\'; break;
                    default: result += escaped; break;
                }
            }
            else {
                result += c;
            }
        }

        return false;
    }

    bool readIdentifier(std::string& result) {
        skipWhitespace();

        if (!std::isalpha(
            static_cast<unsigned char>(peek())
        ) && peek() != '_') {
            return false;
        }

        result.clear();

        while (!finished()) {
            char c = peek();

            if (!std::isalnum(
                static_cast<unsigned char>(c)
            ) && c != '_') {
                break;
            }

            result += get();
        }

        return true;
    }
};

bool startsWith(
    const std::string& value,
    const std::string& prefix
) {
    return value.rfind(prefix, 0) == 0;
}

std::string trim(const std::string& value) {
    std::size_t first = value.find_first_not_of(" \t\r\n");

    if (first == std::string::npos) {
        return {};
    }

    std::size_t last = value.find_last_not_of(" \t\r\n");

    return value.substr(first, last - first + 1);
}

}

bool SXLanguage::loadFile(
    const std::filesystem::path& path
) {
    std::ifstream file(path);

    if (!file.is_open()) {
        setError(1, "Unable to open SXLanguage script: " +
            path.string());

        return false;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    return loadSource(buffer.str());
}

bool SXLanguage::loadSource(const std::string& source) {
    registeredCallbacks.clear();
    lastError.clear();

    return parse(source);
}

bool SXLanguage::parse(const std::string& source) {
    CharacterReader reader{source};

    while (!reader.finished()) {
        reader.skipWhitespace();

        if (reader.finished()) break;

        std::size_t callbackLine = reader.line;

        if (!reader.consumeWord("fnc")) {
            setError(
                reader.line,
                "Expected an SXLanguage callback declaration."
            );

            return false;
        }

        SXCallback callback;
        callback.line = callbackLine;

        if (!reader.readIdentifier(callback.name)) {
            setError(reader.line, "Expected callback name.");
            return false;
        }

        const std::vector<std::string> validCallbacks = {
            "onCreate",
            "onDestroy",
            "onUpdate",
            "onMouseDown",
            "onKeyDown",
            "onCollision",
            "onNewScene"
        };

        if (std::find(
            validCallbacks.begin(),
            validCallbacks.end(),
            callback.name
        ) == validCallbacks.end()) {
            setError(
                callbackLine,
                "Unknown callback: " + callback.name
            );

            return false;
        }

        if (!reader.consume('(')) {
            setError(reader.line, "Expected '(' after callback name.");
            return false;
        }

        if (!reader.readString(callback.objectName)) {
            setError(
                reader.line,
                "Expected quoted object or scene name."
            );

            return false;
        }

        if (reader.consume(',')) {
            if (!reader.readIdentifier(callback.argument)) {
                setError(
                    reader.line,
                    "Expected callback argument."
                );

                return false;
            }
        }

        if (!reader.consume(')')) {
            setError(reader.line, "Expected ')' after callback arguments.");
            return false;
        }

        if (!reader.consume('{')) {
            setError(reader.line, "Expected '{' to begin callback body.");
            return false;
        }

        bool closed = false;

        while (!reader.finished()) {
            reader.skipWhitespace();

            if (reader.peek() == '}') {
                reader.get();
                closed = true;
                break;
            }

            SXCommand command;
            command.line = reader.line;

            std::string statement;
            bool inString = false;
            bool escaped = false;

            while (!reader.finished()) {
                char c = reader.get();

                if (c == '"' && !escaped) {
                    inString = !inString;
                }

                if (c == ';' && !inString) {
                    break;
                }

                if (c == '\n' && !inString) {
                    if (trim(statement).empty()) {
                        continue;
                    }
                }

                if (c == '\\' && !escaped) {
                    escaped = true;
                }
                else {
                    escaped = false;
                }

                statement += c;
            }

            statement = trim(statement);

            if (statement.empty()) {
                if (reader.finished()) break;
                continue;
            }

            command.source = statement;

            if (!validateCommand(command)) {
                return false;
            }

            callback.commands.push_back(command);
        }

        if (!closed) {
            setError(
                callbackLine,
                "Unclosed callback body. Expected '}'."
            );

            return false;
        }

        registeredCallbacks.push_back(callback);
    }

    return true;
}

bool SXLanguage::validateCommand(
    const SXCommand& command
) {
    const std::string& text = command.source;

    if (startsWith(text, "Sao.msg(") ||
        startsWith(text, "Sao.sleep(") ||
        startsWith(text, "Sao:ChangeScene(") ||
        startsWith(text, "Sao:setBckgrnd(") ||
        startsWith(text, "Sao:CreateObj(") ||
        startsWith(text, "Sao:DestroyObj(") ||
        startsWith(text, "Sao:Exit") ||
        startsWith(text, "sound.Play(") ||
        startsWith(text, "object:SetMovement(") ||
        startsWith(text, "object.horizMovement") ||
        startsWith(text, "object.vertMovement") ||
        startsWith(text, "object.position")) {
        return true;
    }

    setError(
        command.line,
        "Unknown or unsupported SXLanguage command: " + text
    );

    return false;
}

bool SXLanguage::invoke(
    const std::string& callbackName,
    const std::string& objectName
) {
    for (const auto& callback : registeredCallbacks) {
        if (callback.name != callbackName ||
            callback.objectName != objectName) {
            continue;
        }

        for (const auto& command : callback.commands) {
            if (!executeCommand(command)) {
                return false;
            }
        }

        return true;
    }

    return true;
}

bool SXLanguage::executeCommand(
    const SXCommand& command
) {
    const std::string& text = command.source;

    if (startsWith(text, "Sao.msg(")) {
        std::size_t first = text.find('"');
        std::size_t last = text.rfind('"');

        if (first == std::string::npos ||
            last == first) {
            setError(command.line, "Invalid Sao.msg() argument.");
            return false;
        }

        std::string message = text.substr(
            first + 1,
            last - first - 1
        );

        if (messageHandler) {
            messageHandler(message);
        }

        return true;
    }

    if (startsWith(text, "Sao:ChangeScene(")) {
        std::size_t first = text.find('"');
        std::size_t last = text.rfind('"');

        if (first == std::string::npos || last == first) {
            setError(command.line, "Invalid scene name.");
            return false;
        }

        std::string scene = text.substr(
            first + 1,
            last - first - 1
        );

        if (sceneHandler) {
            sceneHandler(scene);
        }

        return true;
    }

    if (startsWith(text, "Sao:Exit")) {
        if (exitHandler) {
            exitHandler();
        }

        return true;
    }

    if (commandHandler) {
        commandHandler(command);
        return true;
    }

    setError(
        command.line,
        "The engine has not connected this command yet: " + text
    );

    return false;
}

void SXLanguage::setMessageHandler(MessageHandler handler) {
    messageHandler = std::move(handler);
}

void SXLanguage::setSceneHandler(SceneHandler handler) {
    sceneHandler = std::move(handler);
}

void SXLanguage::setExitHandler(ExitHandler handler) {
    exitHandler = std::move(handler);
}

void SXLanguage::setCommandHandler(CommandHandler handler) {
    commandHandler = std::move(handler);
}

const std::vector<SXCallback>& SXLanguage::callbacks() const {
    return registeredCallbacks;
}

const std::string& SXLanguage::error() const {
    return lastError;
}

bool SXLanguage::hasError() const {
    return !lastError.empty();
}

void SXLanguage::setError(
    std::size_t line,
    const std::string& message
) {
    lastError = "Line " + std::to_string(line) + ": " + message;
}

}
