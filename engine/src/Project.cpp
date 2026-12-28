#include "sao/Project.hpp"

#include <fstream>
#include <sstream>
#include <regex>
#include <stdexcept>

namespace Sao {

namespace {

std::string readFile(const std::filesystem::path& path) {
    std::ifstream file(path);

    if (!file.is_open()) {
        throw std::runtime_error("Unable to open properties.json.");
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    return buffer.str();
}

std::string getString(
    const std::string& json,
    const std::string& key,
    const std::string& fallback = ""
) {
    std::regex expression(
        "\"" + key + "\"\\s*:\\s*\"((?:\\\\.|[^\"])*)\""
    );

    std::smatch match;

    if (std::regex_search(json, match, expression)) {
        return match[1].str();
    }

    return fallback;
}

int getInteger(
    const std::string& json,
    const std::string& key,
    int fallback
) {
    std::regex expression(
        "\"" + key + "\"\\s*:\\s*(-?[0-9]+)"
    );

    std::smatch match;

    if (std::regex_search(json, match, expression)) {
        return std::stoi(match[1].str());
    }

    return fallback;
}

bool getBoolean(
    const std::string& json,
    const std::string& key,
    bool fallback
) {
    std::regex expression(
        "\"" + key + "\"\\s*:\\s*(true|false)"
    );

    std::smatch match;

    if (std::regex_search(json, match, expression)) {
        return match[1].str() == "true";
    }

    return fallback;
}

}

bool Project::load(const std::filesystem::path& directory) {
    loaded = false;
    lastError.clear();
    projectProperties = ProjectProperties{};

    try {
        if (!std::filesystem::exists(directory)) {
            throw std::runtime_error("Project directory does not exist.");
        }

        if (!std::filesystem::is_directory(directory)) {
            throw std::runtime_error("Project path is not a directory.");
        }

        const auto propertiesPath = directory / "properties.json";
        const auto scriptPath = directory / "main.sxl";

        if (!std::filesystem::exists(propertiesPath)) {
            throw std::runtime_error("Missing required file: properties.json");
        }

        if (!std::filesystem::exists(scriptPath)) {
            throw std::runtime_error("Missing required file: main.sxl");
        }

        const std::string json = readFile(propertiesPath);

        if (json.find("\"General\"") == std::string::npos ||
            json.find("\"Window\"") == std::string::npos) {
            throw std::runtime_error(
                "properties.json must contain General and Window sections."
            );
        }

        projectProperties.gameName =
            getString(json, "gameName", "Untitled Game");

        projectProperties.gameVersion =
            getString(json, "gameVersion", "1.0.0");

        projectProperties.gameAuthor =
            getString(json, "gameAuthor");

        projectProperties.packageID =
            getString(json, "packageID");

        projectProperties.icon =
            getString(json, "icon");

        projectProperties.description =
            getString(json, "description");

        projectProperties.platform =
            getString(json, "platform", "Windows 64-bit");

        projectProperties.windowWidth =
            getInteger(json, "windowWidth", 640);

        projectProperties.windowHeight =
            getInteger(json, "windowHeight", 480);

        projectProperties.stepsPerSecond =
            getInteger(json, "stepsPerSecond", 30);

        if (projectProperties.stepsPerSecond <= 0) {
            throw std::runtime_error(
                "Invalid stepsPerSecond. Value must be greater than zero."
            );
        }

        projectProperties.isFullscreen =
            getBoolean(json, "isFullscreen", false);

        if (projectProperties.windowWidth <= 0 ||
            projectProperties.windowHeight <= 0 ||
            projectProperties.windowWidth > 16384 ||
            projectProperties.windowHeight > 16384) {
            throw std::runtime_error("Invalid window dimensions.");
        }

        if (projectProperties.platform != "Windows 64-bit") {
            throw std::runtime_error(
                "Unsupported project platform. Expected Windows 64-bit."
            );
        }

        projectDirectory = std::filesystem::absolute(directory);

        loaded = true;

        return true;
    }
    catch (const std::exception& exception) {
        lastError = exception.what();
        return false;
    }
}

bool Project::isLoaded() const {
    return loaded;
}

const ProjectProperties& Project::properties() const {
    return projectProperties;
}

const std::filesystem::path& Project::directory() const {
    return projectDirectory;
}

std::string Project::error() const {
    return lastError;
}

}
