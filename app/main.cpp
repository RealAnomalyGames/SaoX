#include "sao/Engine.hpp"

#include <iostream>
#include <filesystem>

int main(int argc, char* argv[]) {
    std::filesystem::path projectPath;

    if (argc >= 2) {
        projectPath = argv[1];
    }
    else {
        projectPath = std::filesystem::current_path();
    }

    Sao::Engine engine;

    if (!engine.initialize(projectPath)) {
        std::cerr << "Sao-1X initialization failed.\n";
        return 1;
    }

    engine.run();

    engine.shutdown();

    return 0;
}
