#include "engine.hpp"
#include "lua_runtime.hpp"

#include <filesystem>
#include <iostream>

int main()
{
    std::cout << "============================\n";
    std::cout << "          Sao-1X\n";
    std::cout << "   Game Development Framework\n";
    std::cout << "============================\n\n";

    GameConfig config;

    LuaRuntime lua(config);

    if (!lua.initialize())
    {
        return 1;
    }

    const std::filesystem::path scriptPath = "main.lua";

    if (!std::filesystem::exists(scriptPath))
    {
        std::cerr << "Sao-1X Error: main.lua was not found.\n";
        return 1;
    }

    if (!lua.runFile(scriptPath.string()))
    {
        return 1;
    }

    Engine engine(config);

    if (!engine.initialize())
    {
        return 1;
    }

    return engine.run();
}
