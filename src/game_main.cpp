#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "engine.hpp"
#include "lua_runtime.hpp"

#include <filesystem>
#include <exception>
#include <string>
#include <vector>

namespace
{
    std::filesystem::path getExecutableDirectory()
    {
        std::vector<wchar_t> buffer(32768);

        const DWORD length = GetModuleFileNameW(
            nullptr,
            buffer.data(),
            static_cast<DWORD>(buffer.size())
        );

        if (length == 0 || length >= buffer.size())
        {
            throw std::runtime_error(
                "Could not determine the game executable location."
            );
        }

        return std::filesystem::path(
            std::wstring(buffer.data(), length)
        ).parent_path();
    }

    void showError(const char* message)
    {
        MessageBoxA(
            nullptr,
            message,
            "Game Error",
            MB_OK | MB_ICONERROR
        );
    }
}

int WINAPI WinMain(
    HINSTANCE,
    HINSTANCE,
    LPSTR,
    int
)
{
    try
    {
        // Ensure relative asset paths and high scores use the game folder.
        std::filesystem::current_path(getExecutableDirectory());

        GameConfig config;

        Engine engine(config);

        if (!engine.initialize())
        {
            showError("The game engine could not be initialized.");
            return 1;
        }

        LuaRuntime lua(config, engine);

        if (!lua.initialize())
        {
            showError("The game's scripting runtime could not be initialized.");
            return 1;
        }

        if (!lua.runFile("main.lua"))
        {
            showError("The game could not load main.lua.");
            return 1;
        }

        return engine.run(lua);
    }
    catch (const std::exception& exception)
    {
        showError(exception.what());
        return 1;
    }
    catch (...)
    {
        showError("An unexpected error occurred while starting the game.");
        return 1;
    }
}
