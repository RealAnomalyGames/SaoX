#include "sao/core.hpp"
#include "sao/version.hpp"

#include "sao/project/project_loader.hpp"
#include "sao/script/runtime.hpp"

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
    std::vector<std::string> projectErrors;

    std::cout << "Loading project...\n";

    if (!loader.load(argv[1], project, projectErrors)) {
        std::cerr << "Project loading failed:\n";

        for (const auto& error : projectErrors) {
            std::cerr << "  - " << error << '\n';
        }

        framework.shutdown();
        return 1;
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

    std::size_t objectScriptCount = 0;

    for (const auto& scene : project.scenes) {
        objectScriptCount += scene.objectScripts.size();
    }

    std::cout << "Object scripts: " << objectScriptCount << '\n';
    std::cout << "Assets: " << project.assets.size() << '\n';

    const Sao::Scene* entryScene = nullptr;

    for (const auto& scene : project.scenes) {
        if (scene.name == project.entryScene) {
            entryScene = &scene;
            break;
        }
    }

    if (entryScene == nullptr) {
        std::cerr << "Entry scene was not found.\n";
        framework.shutdown();
        return 1;
    }

    std::cout << "\nExecuting scene: "
              << entryScene->name << '\n';

    Sao::ScriptEngine scriptEngine;
    std::vector<Sao::ScriptError> scriptErrors;

    if (!scriptEngine.executeFile(
        entryScene->mainScript,
        scriptErrors
    )) {
        std::cerr << "\nSXScript execution failed:\n";

        for (const auto& error : scriptErrors) {
            std::cerr << "  " << error.toString() << '\n';
        }

        framework.shutdown();
        return 1;
    }

    std::cout << "\nSXScript execution completed successfully.\n";

    framework.shutdown();

    return 0;
}
