#include "engine.hpp"
#include "lua_runtime.hpp"

#include <filesystem>
#include <iostream>

int main(int argc, char* argv[])
{
    std::cout
        << "============================\n"
        << "          Sao-1X\n"
        << "   Game Development Framework\n"
        << "============================\n\n";

    if (argc > 2)
    {
        std::cerr
            << "Usage: sao1x.exe [path/to/main.lua]\n";

        return 1;
    }

    const std::filesystem::path scriptPath =
        (argc == 2)
            ? argv[1]
            : "main.lua";

    if (!std::filesystem::exists(scriptPath) ||
        !std::filesystem::is_regular_file(scriptPath))
    {
        std::cerr
            << "Sao-1X Error: Lua script not found: "
            << scriptPath.string()
            << '\n';

        return 1;
    }

    GameConfig config;

    Engine engine(config);

    if (!engine.initialize())
        return 1;

    LuaRuntime lua(config, engine);

    if (!lua.initialize())
        return 1;

    if (!lua.runFile(scriptPath.string()))
        return 1;

    std::cout << "Sao-1X: Starting game.\n";

    return engine.run(lua);
}
