
#pragma once

#include "Project.hpp"
#include "Window.hpp"

namespace Sao {

class Engine {
public:
    bool initialize(const std::filesystem::path& projectPath);

    void run();

    void shutdown();

    Project& project();

    Window& window();

private:
    Project currentProject;

    Window gameWindow;

    bool initialized = false;
};

}
