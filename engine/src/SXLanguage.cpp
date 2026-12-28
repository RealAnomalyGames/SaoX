
#include "sao/SXLanguage.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <limits>
#include <sstream>
#include <utility>

namespace Sao {

bool SXLanguage::atEnd() const {
    return tokenPosition >= tokens.size();
}

const SXLanguage::Token* SXLanguage::peek(std::size_t offset) const {
    const std::size_t position = tokenPosition + offset;

    if (position >= tokens.size()) {
        return nullptr;
    }

    return &tokens[position];
}

void SXLanguage::clearError() {
    lastError.clear();
}

bool SXLanguage::hasError() const {
    return !lastError.empty();
}

const std::string& SXLanguage::error() const {
    return lastError;
}

std::uint64_t SXLanguage::currentFrame() const {
    return frameCounter;
}

std::size_t SXLanguage::activeCallbackCount() const {
    return executions.size();
}

void SXLanguage::setError(
    std::size_t line,
    const std::string& message
) {
    std::ostringstream output;

    if (!sourcePath.empty()) {
        output << sourcePath.string() << ":";
    }

    output << line << ": " << message;
    lastError = output.str();
}

void SXLanguage::setHooks(SXRuntimeHooks newHooks) {
    hooks = std::move(newHooks);
}

const std::vector<SXCallback>& SXLanguage::callbacks() const {
    return registeredCallbacks;
}

bool SXLanguage::loadFile(const std::filesystem::path& path) {
    std::ifstream file(path);

    if (!file.is_open()) {
        sourcePath = path;
        setError(1, "Could not open script file.");
        return false;
    }

    std::ostringstream contents;
    contents << file.rdbuf();

    sourcePath = path;
    return loadSource(contents.str());
}

bool SXLanguage::loadSource(const std::string& source) {
    tokens.clear();
    registeredCallbacks.clear();
    executions.clear();

    tokenPosition = 0;
    frameCounter = 0;

    clearError();

    if (!tokenize(source)) {
        return false;
    }

    return parse();
}

// ------------------------------------------------------------
// Lexer
// ------------------------------------------------------------

bool SXLanguage::tokenize(const std::string& source) {
    std::size_t i = 0;
    std::size_t line = 1;

    while (i < source.size()) {
        const char c = source[i];

        if (c == '\n') {
            ++line;
            ++i;
            continue;
        }

        if (std::isspace(static_cast<unsigned char>(c))) {
            ++i;
            continue;
        }

        // Single-line comments.
        if (c == '/' && i + 1 < source.size() &&
            source[i + 1] == '/') {
            while (i < source.size() && source[i] != '\n') {
                ++i;
            }
            continue;
        }

        // Strings.
        if (c == '"') {
            const std::size_t stringLine = line;
            ++i;

            std::string value;
            bool closed = false;

            while (i < source.size()) {
                const char current = source[i++];

                if (current == '"') {
                    closed = true;
                    break;
                }

                if (current == '\n') {
                    ++line;
                }

                if (current == '\\' && i < source.size()) {
                    const char escaped = source[i++];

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
                setError(stringLine, "Unterminated string literal.");
                return false;
            }

            tokens.push_back({value, stringLine, true});
            continue;
        }

        // Identifiers.
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            const std::size_t start = i;

            while (i < source.size()) {
                const char current = source[i];

                if (!std::isalnum(
                    static_cast<unsigned char>(current)
                ) && current != '_') {
                    break;
                }

                ++i;
            }

            tokens.push_back({
                source.substr(start, i - start),
                line,
                false
            });

            continue;
        }

        // Numbers, including decimal values.
        if (std::isdigit(static_cast<unsigned char>(c))) {
            const std::size_t start = i;
            bool decimal = false;

            while (i < source.size()) {
                const char current = source[i];

                if (std::isdigit(
                    static_cast<unsigned char>(current)
                )) {
                    ++i;
                    continue;
                }

                if (current == '.' && !decimal &&
                    i + 1 < source.size() &&
                    std::isdigit(
                        static_cast<unsigned char>(source[i + 1])
                    )) {
                    decimal = true;
                    ++i;
                    continue;
                }

                break;
            }

            tokens.push_back({
                source.substr(start, i - start),
                line,
                false
            });

            continue;
        }

        // Two-character operators.
        if (i + 1 < source.size() &&
            source.substr(i, 2) == "+=") {
            tokens.push_back({"+=", line, false});
            i += 2;
            continue;
        }

        // Single-character punctuation.
        const std::string punctuation = "(){}.,:;=+-";

        if (punctuation.find(c) != std::string::npos) {
            tokens.push_back({std::string(1, c), line, false});
            ++i;
            continue;
        }

        setError(line, std::string("Unexpected character: ") + c);
        return false;
    }

    return true;
}

// ------------------------------------------------------------
// Token helpers
// ------------------------------------------------------------

bool SXLanguage::expect(const std::string& value) {
    if (atEnd()) {
        setError(
            tokens.empty() ? 1 : tokens.back().line,
            "Expected '" + value + "' before end of file."
        );
        return false;
    }

    if (tokens[tokenPosition].isString ||
        tokens[tokenPosition].value != value) {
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
    if (atEnd()) {
        setError(1, "Expected identifier.");
        return false;
    }

    const Token& token = tokens[tokenPosition];

    if (token.isString || token.value.empty() ||
        (!std::isalpha(
            static_cast<unsigned char>(token.value[0])
        ) && token.value[0] != '_')) {
        setError(token.line, "Expected identifier.");
        return false;
    }

    value = token.value;
    ++tokenPosition;
    return true;
}

bool SXLanguage::expectString(std::string& value) {
    if (atEnd() || !tokens[tokenPosition].isString) {
        setError(
            atEnd() ? 1 : tokens[tokenPosition].line,
            "Expected quoted string."
        );
        return false;
    }

    value = tokens[tokenPosition].value;
    ++tokenPosition;
    return true;
}

bool SXLanguage::expectNumber(std::string& value) {
    if (atEnd()) {
        setError(1, "Expected number.");
        return false;
    }

    std::string result;

    if (tokens[tokenPosition].value == "-" &&
        !tokens[tokenPosition].isString) {
        result = "-";
        ++tokenPosition;
    }

    if (atEnd() || tokens[tokenPosition].isString) {
        setError(
            atEnd() ? 1 : tokens[tokenPosition].line,
            "Expected number."
        );
        return false;
    }

    const std::string& number = tokens[tokenPosition].value;

    if (number.empty() ||
        !std::isdigit(static_cast<unsigned char>(number[0]))) {
        setError(tokens[tokenPosition].line, "Expected number.");
        return false;
    }

    result += number;
    ++tokenPosition;

    value = result;
    return true;
}

bool SXLanguage::expectAtom(std::string& value) {
    if (atEnd()) {
        setError(1, "Expected value.");
        return false;
    }

    const Token& token = tokens[tokenPosition];

    if (token.isString) {
        value = token.value;
        ++tokenPosition;
        return true;
    }

    if (token.value == "-" ||
        std::isdigit(static_cast<unsigned char>(token.value[0])) ||
        std::isalpha(static_cast<unsigned char>(token.value[0])) ||
        token.value[0] == '_') {
        value = token.value;
        ++tokenPosition;
        return true;
    }

    setError(token.line, "Expected value.");
    return false;
}

// ------------------------------------------------------------
// Parser
// ------------------------------------------------------------

bool SXLanguage::parse() {
    while (!atEnd()) {
        SXCallback callback;

        if (!parseCallback(callback)) {
            return false;
        }

        for (const SXCallback& existing : registeredCallbacks) {
            if (existing.name == callback.name &&
                existing.target == callback.target) {
                setError(
                    callback.line,
                    "Duplicate callback '" + callback.name +
                    "' for target '" + callback.target + "'."
                );
                return false;
            }
        }

        registeredCallbacks.push_back(std::move(callback));
    }

    return true;
}

bool SXLanguage::parseCallback(SXCallback& callback) {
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

    if (callback.name == "onMouseDown") {
        if (!expect(",")) return false;

        std::string argument;

        if (!expectIdentifier(argument)) return false;

        if (argument != "mouseButtonInt") {
            setError(callback.line,
                "onMouseDown expects mouseButtonInt.");
            return false;
        }

        callback.argumentType = SXCallbackArgument::MouseButton;
    }
    else if (callback.name == "onKeyDown") {
        if (!expect(",")) return false;
        if (!expect("keycode")) return false;
        if (!expect(".")) return false;

        if (!expectIdentifier(callback.argumentValue)) {
            return false;
        }

        callback.argumentType = SXCallbackArgument::KeyCode;
    }
    else if (callback.name == "onCollision") {
        if (!expect(",")) return false;

        std::string argument;

        if (!expectIdentifier(argument)) return false;

        if (argument != "collidedObject") {
            setError(callback.line,
                "onCollision expects collidedObject.");
            return false;
        }

        callback.argumentType = SXCallbackArgument::CollidedObject;
    }
    else if (callback.name == "onNewScene") {
        // The scene name is already supplied by the first argument.
    }
    else if (peek() && peek()->value == ",") {
        setError(callback.line,
            "This callback does not accept a second argument.");
        return false;
    }

    if (!expect(")")) return false;
    if (!expect("{")) return false;

    while (!atEnd() && peek()->value != "}") {
        SXCommand command;

        if (!parseCommand(command)) {
            return false;
        }

        callback.commands.push_back(std::move(command));
    }

    if (!expect("}")) return false;

    return true;
}

bool SXLanguage::parseCommand(SXCommand& command) {
    if (atEnd()) {
        setError(1, "Expected command.");
        return false;
    }

    command.line = peek()->line;

    std::string first = tokens[tokenPosition++].value;

    // --------------------------------------------------------
    // Sao.msg(), Sao.sleep()
    // Sao:ChangeScene(), Sao:Exit
    // Sao:CreateObj(), Sao:DestroyObj(), Sao:setBckgrnd()
    // --------------------------------------------------------

    if (first == "Sao") {
        if (atEnd()) {
            setError(command.line, "Incomplete Sao command.");
            return false;
        }

        const std::string operation = tokens[tokenPosition++].value;

        if (operation == ".") {
            if (atEnd()) {
                setError(command.line, "Expected Sao method.");
                return false;
            }

            const std::string method = tokens[tokenPosition++].value;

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

                if (steps.empty() || steps[0] == '-') {
                    setError(command.line,
                        "Sleep duration must be a non-negative integer.");
                    return false;
                }

                if (steps.find('.') != std::string::npos) {
                    setError(command.line,
                        "Sleep duration must be an integer.");
                    return false;
                }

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
            if (atEnd()) {
                setError(command.line, "Expected Sao command.");
                return false;
            }

            const std::string method = tokens[tokenPosition++].value;

            if (method == "Exit") {
                command.type = SXCommandType::Exit;
            }
            else if (method == "ChangeScene") {
                if (!expect("(")) return false;

                std::string scene;

                if (!expectString(scene)) return false;
                if (!expect(")")) return false;

                command.type = SXCommandType::ChangeScene;
                command.arguments = {scene};
            }
            else if (method == "setBckgrnd") {
                if (!expect("(")) return false;

                std::string image;

                if (!expectString(image)) return false;
                if (!expect(")")) return false;

                command.type = SXCommandType::SetBackground;
                command.arguments = {image};
            }
            else if (method == "CreateObj") {
                if (!expect("(")) return false;

                std::string objectName;
                std::string image;
                std::string x;
                std::string y;

                if (!expectString(objectName)) return false;
                if (!expect(",")) return false;
                if (!expectString(image)) return false;
                if (!expect(",")) return false;
                if (!expectNumber(x)) return false;
                if (!expect(",")) return false;
                if (!expectNumber(y)) return false;

                command.type = SXCommandType::CreateObject;
                command.arguments = {objectName, image, x, y};

                if (peek() && peek()->value == ",") {
                    ++tokenPosition;

                    std::string extra;

                    if (!expectAtom(extra)) return false;

                    command.arguments.push_back(extra);
                }

                if (!expect(")")) return false;
            }
            else if (method == "DestroyObj") {
                if (!expect("(")) return false;

                std::string target;

                if (!expectAtom(target)) return false;
                if (!expect(")")) return false;

                command.type = SXCommandType::DestroyObject;
                command.arguments = {target};
            }
            else {
                setError(command.line, "Unknown Sao command: " + method);
                return false;
            }
        }
        else {
            setError(command.line, "Expected '.' or ':' after Sao.");
            return false;
        }
    }

    // --------------------------------------------------------
    // sound.Play()
    // --------------------------------------------------------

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

    // --------------------------------------------------------
    // object:SetMovement()
    // object.horizMovement = ...
    // object.vertMovement = ...
    // object.position = ...
    // object.position += ...
    // --------------------------------------------------------

    else if (first == "object") {
        if (atEnd()) {
            setError(command.line, "Incomplete object command.");
            return false;
        }

        const std::string operation = tokens[tokenPosition++].value;

        if (operation == ":") {
            if (!expect("SetMovement")) return false;
            if (!expect("(")) return false;

            std::string direction;
            std::string speed;

            if (!expectAtom(direction)) return false;
            if (!expect(",")) return false;
            if (!expectNumber(speed)) return false;

            command.type = SXCommandType::SetMovement;
            command.arguments = {direction, speed};

            if (peek() && peek()->value == ",") {
                ++tokenPosition;

                std::string extra;

                if (!expectAtom(extra)) return false;

                command.arguments.push_back(extra);
            }

            if (!expect(")")) return false;
        }
        else if (operation == ".") {
            if (atEnd()) {
                setError(command.line, "Expected object property.");
                return false;
            }

            const std::string property = tokens[tokenPosition++].value;

            if (property == "position") {
                if (atEnd()) {
                    setError(command.line, "Expected position operator.");
                    return false;
                }

                const std::string assignment =
                    tokens[tokenPosition++].value;

                if (assignment != "=" && assignment != "+=") {
                    setError(command.line,
                        "Expected '=' or '+=' for position.");
                    return false;
                }

                if (peek() && peek()->value == "Vec2Random") {
                    ++tokenPosition;

                    if (assignment != "=") {
                        setError(command.line,
                            "Vec2Random only supports assignment.");
                        return false;
                    }

                    command.type = SXCommandType::SetRandomPosition;
                }
                else {
                    if (!expect("Vec2")) return false;
                    if (!expect("(")) return false;

                    std::string x;
                    std::string y;

                    if (!expectNumber(x)) return false;
                    if (!expect(",")) return false;
                    if (!expectNumber(y)) return false;
                    if (!expect(")")) return false;

                    command.type =
                        assignment == "+="
                            ? SXCommandType::AddPosition
                            : SXCommandType::SetPosition;

                    command.arguments = {x, y};
                }
            }
            else if (property == "horizMovement" ||
                     property == "vertMovement") {
                if (!expect("=")) return false;

                std::string speed;

                if (!expectNumber(speed)) return false;

                command.type =
                    property == "horizMovement"
                        ? SXCommandType::SetHorizontalMovement
                        : SXCommandType::SetVerticalMovement;

                command.arguments = {speed};
            }
            else {
                setError(command.line,
                    "Unknown object property: " + property);
                return false;
            }
        }
        else {
            setError(command.line, "Expected ':' or '.' after object.");
            return false;
        }
    }

    else {
        setError(command.line, "Unknown command: " + first);
        return false;
    }

    return expect(";");
}

// ------------------------------------------------------------
// Runtime
// ------------------------------------------------------------

bool SXLanguage::invoke(
    const std::string& callbackName,
    const std::string& target,
    const std::string& eventArgument
) {
    clearError();

    bool found = false;

    for (std::size_t i = 0; i < registeredCallbacks.size(); ++i) {
        const SXCallback& callback = registeredCallbacks[i];

        if (callback.name != callbackName ||
            callback.target != target) {
            continue;
        }

        found = true;

        Execution execution;
        execution.callbackIndex = i;
        execution.commandIndex = 0;
        execution.eventArgument = eventArgument;

        executions.push_back(std::move(execution));
    }

    if (!found) {
        return true;
    }

    // Start newly invoked callbacks immediately.
    for (std::size_t i = 0; i < executions.size(); ++i) {
        if (executions[i].callbackIndex >= registeredCallbacks.size()) {
            continue;
        }

        executeReady(executions[i]);

        if (hasError()) {
            return false;
        }
    }

    return true;
}

void SXLanguage::update() {
    ++frameCounter;

    for (std::size_t i = 0; i < executions.size();) {
        Execution& execution = executions[i];

        if (execution.sleeping &&
            frameCounter < execution.wakeFrame) {
            ++i;
            continue;
        }

        execution.sleeping = false;

        executeReady(execution);

        if (hasError()) {
            executions.erase(executions.begin() + i);
            continue;
        }

        const SXCallback& callback =
            registeredCallbacks[execution.callbackIndex];

        if (!execution.sleeping &&
            execution.commandIndex >= callback.commands.size()) {
            executions.erase(executions.begin() + i);
            continue;
        }

        ++i;
    }
}

void SXLanguage::executeReady(Execution& execution) {
    const SXCallback& callback =
        registeredCallbacks[execution.callbackIndex];

    while (execution.commandIndex < callback.commands.size()) {
        const SXCommand& command =
            callback.commands[execution.commandIndex++];

        if (!execute(execution, command)) {
            return;
        }

        if (execution.sleeping) {
            return;
        }
    }
}

bool SXLanguage::execute(
    Execution& execution,
    const SXCommand& command
) {
    switch (command.type) {
        case SXCommandType::Message: {
            if (hooks.message) {
                hooks.message(command.arguments[0]);
            }
            return true;
        }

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

            execution.wakeFrame = frameCounter + steps;
            execution.sleeping = true;
            return true;
        }

        case SXCommandType::ChangeScene: {
            if (hooks.clearMessage) {
                hooks.clearMessage();
            }

            if (hooks.changeScene) {
                hooks.changeScene(command.arguments[0]);
            }

            return true;
        }

        case SXCommandType::Exit: {
            if (hooks.exit) {
                hooks.exit();
            }

            return true;
        }

        default: {
            if (!hooks.engineCommand) {
                setError(
                    command.line,
                    "Engine command handler is not connected."
                );
                return false;
            }

            std::string errorMessage;

            if (!hooks.engineCommand(command, errorMessage)) {
                if (errorMessage.empty()) {
                    errorMessage = "Engine rejected command.";
                }

                setError(command.line, errorMessage);
                return false;
            }

            return true;
        }
    }
}

}
