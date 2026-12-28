#pragma once

#include "Project.hpp"
#include "Window.hpp"
#include "SXLanguage.hpp"

#include <filesystem>

namespace Sao {

class Engine {
public:
    bool initialize(const std::filesystem::path& projectPath);
    void run();
    void shutdown();

    Project& project();
    Window& window();
    SXLanguage& language();

private:
    Project currentProject;
    Window gameWindow;
    SXLanguage scriptRuntime;

    bool initialized = false;
    bool started = false;
};

}
