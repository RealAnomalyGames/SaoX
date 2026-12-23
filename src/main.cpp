#include "sao/core.hpp"
#include "sao/version.hpp"
#include "sao/project/project_loader.hpp"
#include "sao/runtime/project_runtime.hpp"

#include <iostream>
#include <chrono>
#include <thread>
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
        for (const auto& error : projectErrors)
            std::cerr << "  - " << error << '\n';
        framework.shutdown();
        return 1;
    }

    std::cout << "\nProject loaded successfully!\n"
              << "Name: " << project.name << '\n'
              << "Version: " << project.version << '\n'
              << "Package ID: " << project.packageId << '\n'
              << "Window: " << project.windowWidth << "x" << project.windowHeight << '\n'
              << "Maximum FPS: " << project.maxFPS << '\n'
              << "Entry scene: " << project.entryScene << '\n'
              << "Scenes: " << project.scenes.size() << '\n';

    std::size_t objectScriptCount = 0;
    for (const auto& scene : project.scenes)
        objectScriptCount += scene.objectScripts.size();
    std::cout << "Object scripts: " << objectScriptCount << '\n'
              << "Assets: " << project.assets.size() << '\n';

    Sao::ProjectRuntime runtime;
    std::vector<Sao::RuntimeError> runtimeErrors;
    std::cout << "\nStarting project runtime...\n";
    if (!runtime.start(project, runtimeErrors)) {
        std::cerr << "Project runtime failed:\n";
        for (const auto& error : runtimeErrors)
            std::cerr << "  " << error.source << ": " << error.message << '\n';
        framework.shutdown();
        return 1;
    }

    std::cout << "Project runtime started successfully.\n"
              << "Active scene: " << runtime.activeSceneName() << '\n'
              << "Object instances: " << runtime.objects().size() << '\n';

    // M5 runtime loop: advances scene timers until SXScript requests Exit.
    // Rendering and physical input are intentionally supplied by later milestones.
    using Clock = std::chrono::steady_clock;
    auto previousFrame = Clock::now();
    while (runtime.isRunning() && !runtime.shouldExit()) {
        const auto now = Clock::now();
        const std::chrono::duration<double> elapsed = now - previousFrame;
        previousFrame = now;
        runtime.update(elapsed.count());
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    if (runtime.shouldExit())
        std::cout << "SXScript requested game exit.\n";

    runtime.stop();
    framework.shutdown();
    return 0;
}
