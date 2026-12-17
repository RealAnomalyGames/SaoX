
#include "sao/core.hpp"
#include "sao/version.hpp"

#include "sao/project/project_loader.hpp"

#include <iostream>
#include <string>
#include <vector>

int main(int argc, char* argv[]) {
    std::cout << SAO_FRAMEWORK_NAME
              << " v" << SAO_VERSION_STRING << '\n';

    Sao::Core framework;

    if (!framework.initialize()) {
        std::cerr << "Failed to initialize Sao-1X.\n";
        return 1;
    }

    std::cout << "Framework initialized successfully.\n";

    if (argc < 2) {
        std::cerr << "Usage: sao1x.exe <project.sxproj>\n";
        framework.shutdown();
        return 1;
    }

    Sao::ProjectLoader loader;
    Sao::Project project;
    std::vector<std::string> errors;

    std::cout << "Loading project...\n";

    if (!loader.load(argv[1], project, errors)) {
        std::cerr << "Project loading failed:\n";

        for (const auto& error : errors) {
            std::cerr << "  - " << error << '\n';
        }

        framework.shutdown();
        return 1;
    }

    size_t objectScriptCount = 0;

    for (const auto& scene : project.scenes) {
        objectScriptCount += scene.objectScripts.size();
    }

    std::cout << "\nProject loaded successfully!\n";
    std::cout << "Name: " << project.name << '\n';
    std::cout << "Version: " << project.version << '\n';
    std::cout << "Package ID: " << project.packageId << '\n';

    std::cout << "Window: "
              << project.windowWidth << "x"
              << project.windowHeight << '\n';

    std::cout << "Maximum FPS: " << project.maxFPS << '\n';
    std::cout << "Entry scene: " << project.entryScene << '\n';

    std::cout << "Scenes: " << project.scenes.size() << '\n';
    std::cout << "Object scripts: " << objectScriptCount << '\n';
    std::cout << "Assets: " << project.assets.size() << '\n';

    std::cout << "\nRegistered scenes:\n";

    for (const auto& scene : project.scenes) {
        std::cout << "  - " << scene.name
                  << " (" << scene.objectScripts.size()
                  << " object scripts)\n";
    }

    std::cout << "\nProject system initialized successfully.\n";

    framework.shutdown();

    return 0;
}
