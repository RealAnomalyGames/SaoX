#include "engine.hpp"
#include "lua_runtime.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char* argv[])
{
    std::cout << "============================\n";
    std::cout << "          Sao-1X\n";
    std::cout << "   Game Development Framework\n";
    std::cout << "============================\n\n";

    if (argc > 2)
    {
        std::cerr << "Usage: sao1x.exe [path/to/main.lua]\n";
        return 1;
    }

    const std::filesystem::path scriptPath =
        (argc == 2) ? argv[1] : "main.lua";

    if (!std::filesystem::exists(scriptPath))
    {
        std::cerr << "Sao-1X Error: Lua script not found: "
                  << scriptPath.string() << '\n';
        return 1;
    }

    if (!std::filesystem::is_regular_file(scriptPath))
    {
        std::cerr << "Sao-1X Error: The specified path is not a file.\n";
        return 1;
    }

    GameConfig config;

    LuaRuntime lua(config);

    if (!lua.initialize())
    {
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
