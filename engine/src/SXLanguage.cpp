#include "sao/SXLanguage.hpp"

#include <fstream>
#include <sstream>
#include <cctype>
#include <algorithm>
#include <limits>

namespace Sao {

bool SXLanguage::loadFile(const std::filesystem::path& path) {
    std::ifstream file(path);

    if (!file) {
        setError(1, "Could not open script file: " + path.string());
        return false;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    return loadSource(buffer.str());
}

bool SXLanguage::loadSource(const std::string& source) {
    tokens.clear();
    registeredCallbacks.clear();

    tokenPosition = 0;
    frameCounter = 0;
    wakeFrame = 0;
    sleeping = false;
    running = false;
    activeCallback = 0;
    activeCommand = 0;

    clearError();

    return tokenize(source) && parse();
}

bool SXLanguage::tokenize(const std::string& source) {
    std::size_t i = 0;
    std::size_t line = 1;

    while (i < source.size()) {
        char c = source[i];

        if (c == '\n') {
            ++line;
            ++i;
            continue;
        }

        if (std::isspace(static_cast<unsigned char>(c))) {
            ++i;
            continue;
        }

        if (c == '/' && i + 1 < source.size() &&
            source[i + 1] == '/') {
            while (i < source.size() && source[i] != '\n') {
                ++i;
            }
            continue;
        }

        if (c == '"') {
            const std::size_t tokenLine = line;
            ++i;

            std::string value;
            bool closed = false;

            while (i < source.size()) {
                char current = source[i++];

                if (current == '"') {
                    closed = true;
                    break;
                }

                if (current == '\n') {
                    ++line;
                }

                if (current == '\\' && i < source.size()) {
                    char escaped = source[i++];

                    switch (escaped) {
                        case 'n': value += '\n'; break;
                        case 't': value += '\t'; break;
                        case '"': value += '"'; break;
                        case '\\': value += '\\'; break;
                        default: value += escaped; break;
                    }
                }
                else {
                    value += current;
                }
            }

            if (!closed) {
                setError(tokenLine, "Unterminated string literal.");
                return false;
            }

            tokens.push_back({value, tokenLine});
            tokens.push_back({"<STRING>", tokenLine});
            continue;
        }

        if (std::isalpha(static_cast<unsigned char>(c)) ||
            c == '_') {
            const std::size_t start = i;

            while (i < source.size()) {
                char current = source[i];

                if (!std::isalnum(
                    static_cast<unsigned char>(current)
                ) && current != '_') {
                    break;
                }

                ++i;
            }

            tokens.push_back({
                source.substr(start, i - start),
                line
            });

            continue;
        }

        if (std::isdigit(static_cast<unsigned char>(c))) {
            const std::size_t start = i;
            bool decimal = false;

            while (i < source.size()) {
                char current = source[i];

                if (std::isdigit(
                    static_cast<unsigned char>(current)
                )) {
                    ++i;
                }
                else if (current == '.' && !decimal) {
                    decimal = true;
                    ++i;
                }
                else {
                    break;
                }
            }

            tokens.push_back({
                source.substr(start, i - start),
                line
            });

            continue;
        }

        if (i + 1 < source.size() &&
            source.substr(i, 2) == "+=") {
            tokens.push_back({"+=", line});
            i += 2;
            continue;
        }

        tokens.push_back({std::string(1, c), line});
        ++i;
    }

    return true;
}

bool SXLanguage::expect(const std::string& value) {
    if (tokenPosition >= tokens.size()) {
        setError(
            tokens.empty() ? 1 : tokens.back().line,
            "Expected '" + value + "', reached end of file."
        );
        return false;
    }

    if (tokens[tokenPosition].value != value) {
        setError(
            tokens[tokenPosition].line,
            "Expected '" + value + "', found '" +
            tokens[tokenPosition].value + "'."
        );
        return false;
    }

    ++tokenPosition;
    return true;
}

bool SXLanguage::expectIdentifier(std::string& value) {
    if (tokenPosition >= tokens.size()) {
        setError(1, "Expected identifier.");
        return false;
    }

    const auto& token = tokens[tokenPosition];

    if (token.value.empty() ||
        (!std::isalpha(static_cast<unsigned char>(token.value[0])) &&
         token.value[0] != '_')) {
        setError(token.line, "Expected identifier.");
        return false;
    }

    value = token.value;
    ++tokenPosition;
    return true;
}

bool SXLanguage::expectString(std::string& value) {
    if (tokenPosition + 1 >= tokens.size() ||
        tokens[tokenPosition + 1].value != "<STRING>") {
        setError(
            tokenPosition < tokens.size()
                ? tokens[tokenPosition].line : 1,
            "Expected quoted string."
        );
        return false;
    }

    value = tokens[tokenPosition].value;
    tokenPosition += 2;
    return true;
}

bool SXLanguage::expectNumber(std::string& value) {
    if (tokenPosition >= tokens.size()) {
        setError(1, "Expected number.");
        return false;
    }

    const auto& token = tokens[tokenPosition];

    if (token.value.empty() ||
        !std::isdigit(static_cast<unsigned char>(token.value[0]))) {
        setError(token.line, "Expected non-negative numeric value.");
        return false;
    }

    value = token.value;
    ++tokenPosition;
    return true;
}

bool SXLanguage::parse() {
    while (tokenPosition < tokens.size()) {
        if (!parseCallback()) {
            return false;
        }
    }

    return true;
}

bool SXLanguage::parseCallback() {
    SXCallback callback;

    if (!expect("fnc")) {
        return false;
    }

    callback.line = tokens[tokenPosition - 1].line;

    if (!expectIdentifier(callback.name)) {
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
        setError(callback.line, "Unknown callback: " + callback.name);
        return false;
    }

    if (!expect("(")) return false;
    if (!expectString(callback.target)) return false;

    if (tokenPosition < tokens.size() &&
        tokens[tokenPosition].value == ",") {
        ++tokenPosition;

        std::string argument;

        if (!expectIdentifier(argument)) {
            return false;
        }

        if (callback.name == "onMouseDown" &&
            argument != "mouseButtonInt") {
            setError(callback.line,
                "onMouseDown expects mouseButtonInt.");
            return false;
        }

        if (callback.name == "onKeyDown" &&
            argument != "keycode") {
            setError(callback.line,
                "onKeyDown expects keycode.");
            return false;
        }

        if (callback.name == "onCollision" &&
            argument != "collidedObject") {
            setError(callback.line,
                "onCollision expects collidedObject.");
            return false;
        }
    }

    if (!expect(")")) return false;
    if (!expect("{")) return false;

    while (tokenPosition < tokens.size() &&
           tokens[tokenPosition].value != "}") {
        SXCommand command;

        if (!parseCommand(command)) {
            return false;
        }

        callback.commands.push_back(command);
    }

    if (!expect("}")) return false;

    registeredCallbacks.push_back(std::move(callback));
    return true;
}

bool SXLanguage::parseCommand(SXCommand& command) {
    if (tokenPosition >= tokens.size()) {
        setError(1, "Expected command.");
        return false;
    }

    command.line = tokens[tokenPosition].line;

    std::string first = tokens[tokenPosition++].value;

    if (first == "Sao") {
        if (tokenPosition >= tokens.size()) {
            setError(command.line, "Incomplete Sao command.");
            return false;
        }

        std::string operation = tokens[tokenPosition++].value;

        if (operation == ".") {
            if (tokenPosition >= tokens.size()) {
                setError(command.line, "Expected Sao method.");
                return false;
            }

            std::string method = tokens[tokenPosition++].value;

            if (!expect("(")) return false;

            if (method == "msg") {
                std::string message;

                if (!expectString(message)) return false;
                if (!expect(")")) return false;

                command.type = SXCommandType::Message;
                command.arguments = {message};
            }
            else if (method == "sleep") {
                std::string steps;

                if (!expectNumber(steps)) return false;
                if (!expect(")")) return false;

                command.type = SXCommandType::Sleep;
                command.arguments = {steps};
            }
            else {
                setError(command.line, "Unknown Sao method: " + method);
                return false;
            }
        }
        else if (operation == ":") {
            if (tokenPosition >= tokens.size()) {
                setError(command.line, "Expected Sao command.");
                return false;
            }

            std::string name = tokens[tokenPosition++].value;

            if (name == "Exit") {
                command.type = SXCommandType::Exit;
            }
            else if (name == "ChangeScene") {
                if (!expect("(")) return false;

                std::string scene;

                if (!expectString(scene)) return false;
                if (!expect(")")) return false;

                command.type = SXCommandType::ChangeScene;
                command.arguments = {scene};
            }
            else {
                setError(command.line, "Unknown Sao command: " + name);
                return false;
            }
        }
        else {
            setError(command.line, "Expected '.' or ':' after Sao.");
            return false;
        }
    }
    else if (first == "Sao") {
        setError(command.line, "Invalid Sao command.");
        return false;
    }
    else if (first == "sound") {
        if (!expect(".")) return false;
        if (!expect("Play")) return false;
        if (!expect("(")) return false;

        std::string audio;

        if (!expectString(audio)) return false;
        if (!expect(")")) return false;

        command.type = SXCommandType::PlaySound;
        command.arguments = {audio};
    }
    else if (first == "object") {
        if (tokenPosition >= tokens.size()) {
            setError(command.line, "Incomplete object command.");
            return false;
        }

        std::string operation = tokens[tokenPosition++].value;

        if (operation == ":") {
            if (!expect("SetMovement")) return false;
            if (!expect("(")) return false;

            std::string direction;
            std::string speed;

            if (!expectIdentifier(direction)) return false;
            if (!expect(",")) return false;
            if (!expectNumber(speed)) return false;

            command.type = SXCommandType::SetMovement;
            command.arguments = {direction, speed};

            if (tokenPosition < tokens.size() &&
                tokens[tokenPosition].value == ",") {
                ++tokenPosition;

                std::string relevant;

                if (!expectIdentifier(relevant)) return false;

                command.arguments.push_back(relevant);
            }

            if (!expect(")")) return false;
        }
        else if (operation == ".") {
            if (tokenPosition >= tokens.size()) {
                setError(command.line, "Expected object property.");
                return false;
            }

            std::string property = tokens[tokenPosition++].value;

            if (property == "position") {
                if (tokenPosition >= tokens.size()) {
                    setError(command.line, "Expected position operator.");
                    return false;
                }

                std::string positionOperator =
                    tokens[tokenPosition++].value;

                if (positionOperator != "=" &&
                    positionOperator != "+=") {
                    setError(command.line, "Expected '=' or '+='.");
                    return false;
                }

                if (!expect("Vec2")) return false;
                if (!expect("(")) return false;

                std::string x;
                std::string y;

                if (!expectNumber(x)) return false;
                if (!expect(",")) return false;
                if (!expectNumber(y)) return false;
                if (!expect(")")) return false;

                command.type =
                    positionOperator == "+="
                        ? SXCommandType::AddPosition
                        : SXCommandType::SetPosition;

                command.arguments = {x, y};
            }
            else {
                if (!expect("=")) return false;

                std::string value;

                if (!expectNumber(value)) return false;

                if (property == "horizMovement") {
                    command.type =
                        SXCommandType::SetHorizontalMovement;
                }
                else if (property == "vertMovement") {
                    command.type =
                        SXCommandType::SetVerticalMovement;
                }
                else {
                    setError(command.line, "Unsupported object property.");
                    return false;
                }

                command.arguments = {value};
            }
        }
        else {
            setError(command.line, "Invalid object command.");
            return false;
        }
    }
    else {
        setError(command.line, "Unknown command: " + first);
        return false;
    }

    if (!expect(";")) {
        return false;
    }

    return true;
}

bool SXLanguage::invoke(
    const std::string& callback,
    const std::string& target
) {
    clearError();

    if (running) {
        setError(1, "Cannot invoke a callback while another is running.");
        return false;
    }

    for (std::size_t i = 0; i < registeredCallbacks.size(); ++i) {
        if (registeredCallbacks[i].name != callback ||
            registeredCallbacks[i].target != target) {
            continue;
        }

        activeCallback = i;
        activeCommand = 0;
        running = true;
        sleeping = false;

        update();
        return !hasError();
    }

    return true;
}

void SXLanguage::update() {
    ++frameCounter;

    if (!running) {
        return;
    }

    if (sleeping) {
        if (frameCounter < wakeFrame) {
            return;
        }

        sleeping = false;
    }

    while (running) {
        const auto& commands =
            registeredCallbacks[activeCallback].commands;

        if (activeCommand >= commands.size()) {
            running = false;
            return;
        }

        const SXCommand& command = commands[activeCommand++];

        if (!execute(command)) {
            running = false;
            return;
        }

        if (sleeping) {
            return;
        }
    }
}

bool SXLanguage::execute(const SXCommand& command) {
    switch (command.type) {
        case SXCommandType::Message:
            if (hooks.message) {
                hooks.message(command.arguments[0]);
            }
            return true;

        case SXCommandType::ChangeScene:
            if (hooks.changeScene) {
                hooks.changeScene(command.arguments[0]);
            }
            return true;

        case SXCommandType::Exit:
            running = false;

            if (hooks.exit) {
                hooks.exit();
            }

            return true;

        case SXCommandType::Sleep: {
            std::uint64_t steps = 0;

            try {
                steps = std::stoull(command.arguments[0]);
            }
            catch (...) {
                setError(command.line, "Invalid sleep duration.");
                return false;
            }

            if (steps == 0) {
                return true;
            }

            if (steps >
                std::numeric_limits<std::uint64_t>::max() - frameCounter) {
                setError(command.line, "Sleep duration is too large.");
                return false;
            }

            wakeFrame = frameCounter + steps;
            sleeping = true;
            return true;
        }

        default:
            if (!hooks.engineCommand) {
                setError(
                    command.line,
                    "Engine command handler is not connected."
                );
                return false;
            }

            hooks.engineCommand(command);
            return true;
    }
}

void SXLanguage::setHooks(SXRuntimeHooks newHooks) {
    hooks = std::move(newHooks);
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

void SXLanguage::clearError() {
    lastError.clear();
}

void SXLanguage::setError(
    std::size_t line,
    const std::string& message
) {
    lastError = "Line " + std::to_string(line) + ": " + message;
}

}
