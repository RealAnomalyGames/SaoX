#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Sao {

struct ObjectScript {
    std::string name;
    std::filesystem::path path;
};

struct Scene {
    std::string name;
    std::filesystem::path directory;
    std::filesystem::path mainScript;

    std::vector<ObjectScript> objectScripts;
};

struct Asset {
    std::string relativePath;
    std::filesystem::path absolutePath;
};

struct Project {
    std::string name;
    std::string version;
    std::string packageId;

    int windowWidth = 1280;
    int windowHeight = 720;
    int maxFPS = 60;

    std::filesystem::path rootDirectory;

    std::vector<Scene> scenes;
    std::vector<Asset> assets;

    std::string entryScene = "main";
};

}
