
#pragma once

#include <string>
#include <filesystem>

namespace Sao {

struct ProjectProperties {
    std::string gameName;
    std::string gameVersion;
    std::string gameAuthor;
    std::string packageID;
    std::string icon;
    std::string description;
    std::string platform = "Windows 64-bit";

    int windowWidth = 640;
    int windowHeight = 480;
    int stepsPerSecond = 30;
    bool isFullscreen = false;
};

class Project {
public:
    bool load(const std::filesystem::path& directory);

    bool isLoaded() const;

    const ProjectProperties& properties() const;

    const std::filesystem::path& directory() const;

    std::string error() const;

private:
    bool loaded = false;

    ProjectProperties projectProperties;

    std::filesystem::path projectDirectory;

    std::string lastError;
};

}
