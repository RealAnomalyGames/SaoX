#include "engine.hpp"
#include "lua_runtime.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#ifndef SAO1X_VERSION
#define SAO1X_VERSION "1.0.0"
#endif

namespace
{
    namespace fs = std::filesystem;

    void printBanner()
    {
        std::cout
            << "============================\n"
            << "          Sao-1X\n"
            << "   Game Development Framework\n"
            << "============================\n\n";
    }

    void printHelp()
    {
        std::cout
            << "Sao-1X " << SAO1X_VERSION << "\n\n"
            << "Usage:\n"
            << "  sao1x [main.lua]\n"
            << "  sao1x run [main.lua]\n"
            << "  sao1x export [project-directory] [options]\n"
            << "  sao1x --help\n"
            << "  sao1x --version\n\n"
            << "Commands:\n"
            << "  run       Run a Lua game script.\n"
            << "  export    Export a standalone Windows game.\n\n"
            << "Export options:\n"
            << "  --target <target>   Export target. Default:\n"
            << "                      windows-64-bit-modern\n"
            << "  --name <name>       Set the exported game name.\n"
            << "  --output <path>     Set the output directory.\n\n"
            << "Available targets:\n"
            << "  windows-64-bit-modern\n\n"
            << "Examples:\n"
            << "  sao1x main.lua\n"
            << "  sao1x run\n"
            << "  sao1x export\n"
            << "  sao1x export --target windows-64-bit-modern\n"
            << "  sao1x export MyGame --name MyGame\n"
            << "  sao1x export MyGame --output releases/MyGame\n";
    }

    fs::path executablePath()
    {
#ifdef _WIN32
        std::vector<wchar_t> buffer(32768);

        DWORD length = GetModuleFileNameW(
            nullptr,
            buffer.data(),
            static_cast<DWORD>(buffer.size())
        );

        if (length == 0 || length >= buffer.size())
            throw std::runtime_error(
                "Could not determine the Sao-1X executable location."
            );

        return fs::path(
            std::wstring(buffer.data(), length)
        );
#else
        throw std::runtime_error(
            "Sao-1X currently supports Windows exports only."
        );
#endif
    }

    std::string sanitizeGameName(const std::string& input)
    {
        std::string result;

        for (unsigned char character : input)
        {
            if (character < 32 ||
                character == '<' ||
                character == '>' ||
                character == ':' ||
                character == '"' ||
                character == '/' ||
                character == '\\' ||
                character == '|' ||
                character == '?' ||
                character == '*')
            {
                continue;
            }

            result.push_back(static_cast<char>(character));
        }

        while (!result.empty() &&
               (result.back() == '.' || result.back() == ' '))
        {
            result.pop_back();
        }

        if (result.empty())
            result = "Game";

        return result;
    }

    bool isWithinDirectory(
        const fs::path& child,
        const fs::path& parent
    )
    {
        auto childIterator = child.begin();
        auto parentIterator = parent.begin();

        while (parentIterator != parent.end())
        {
            if (childIterator == child.end() ||
                *childIterator != *parentIterator)
            {
                return false;
            }

            ++childIterator;
            ++parentIterator;
        }

        return true;
    }

    void copyFile(
        const fs::path& source,
        const fs::path& destination
    )
    {
        std::error_code error;

        fs::copy_file(
            source,
            destination,
            fs::copy_options::overwrite_existing,
            error
        );

        if (error)
        {
            throw std::runtime_error(
                "Could not copy '" + source.string() +
                "': " + error.message()
            );
        }
    }

    void copyAssets(
        const fs::path& projectDirectory,
        const fs::path& outputDirectory
    )
    {
        const fs::path sourceAssets =
            projectDirectory / "assets";

        if (!fs::exists(sourceAssets))
            return;

        if (!fs::is_directory(sourceAssets))
        {
            throw std::runtime_error(
                "'assets' exists but is not a directory."
            );
        }

        const fs::path destinationAssets =
            outputDirectory / "assets";

        std::error_code error;

        fs::create_directories(destinationAssets, error);

        if (error)
        {
            throw std::runtime_error(
                "Could not create the assets directory: " +
                error.message()
            );
        }

        fs::copy(
            sourceAssets,
            destinationAssets,
            fs::copy_options::recursive |
            fs::copy_options::overwrite_existing,
            error
        );

        if (error)
        {
            throw std::runtime_error(
                "Could not package game assets: " +
                error.message()
            );
        }
    }

    void copyRuntimeDependencies(
        const fs::path& executableDirectory,
        const fs::path& outputDirectory
    )
    {
        std::error_code error;

        int copiedCount = 0;

        for (const auto& entry :
             fs::directory_iterator(executableDirectory))
        {
            if (!entry.is_regular_file())
                continue;

            std::string extension =
                entry.path().extension().string();

            std::transform(
                extension.begin(),
                extension.end(),
                extension.begin(),
                [](unsigned char character)
                {
                    return static_cast<char>(
                        std::tolower(character)
                    );
                }
            );

            if (extension != ".dll")
                continue;

            copyFile(
                entry.path(),
                outputDirectory / entry.path().filename()
            );

            ++copiedCount;
        }

        if (copiedCount == 0)
        {
            throw std::runtime_error(
                "No runtime DLL files were found beside sao1x.exe."
            );
        }

        const std::vector<std::string> requiredLibraries = {
            "SDL3.dll",
            "SDL3_image.dll",
            "SDL3_mixer.dll"
        };

        for (const std::string& library : requiredLibraries)
        {
            if (!fs::exists(outputDirectory / library))
            {
                throw std::runtime_error(
                    "Required runtime dependency is missing: " +
                    library
                );
            }
        }

        std::cout
            << "Packaged " << copiedCount
            << " runtime DLL files.\n";
    }

    int runGame(const fs::path& scriptPath)
    {
        if (!fs::exists(scriptPath) ||
            !fs::is_regular_file(scriptPath))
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

    int exportGame(
        const fs::path& projectDirectory,
        const std::string& target,
        const std::string& requestedName,
        const fs::path& requestedOutput
    )
    {
        if (target != "windows-64-bit-modern")
        {
            throw std::runtime_error(
                "Unsupported export target: " + target
            );
        }

        const fs::path project =
            fs::absolute(projectDirectory).lexically_normal();

        if (!fs::exists(project) || !fs::is_directory(project))
        {
            throw std::runtime_error(
                "Project directory does not exist: " +
                project.string()
            );
        }

        const fs::path mainScript = project / "main.lua";

        if (!fs::exists(mainScript) ||
            !fs::is_regular_file(mainScript))
        {
            throw std::runtime_error(
                "The project must contain a main.lua file."
            );
        }

        std::string gameName = requestedName.empty()
            ? project.filename().string()
            : requestedName;

        gameName = sanitizeGameName(gameName);

        fs::path outputDirectory;

        if (requestedOutput.empty())
        {
            outputDirectory =
                project /
                "build" /
                "Windows-64-bit-Modern" /
                gameName;
        }
        else
        {
            outputDirectory = requestedOutput;
        }

        outputDirectory =
            fs::absolute(outputDirectory).lexically_normal();

        const fs::path assetsDirectory =
            (project / "assets").lexically_normal();

        if (outputDirectory == project ||
            isWithinDirectory(outputDirectory, assetsDirectory))
        {
            throw std::runtime_error(
                "The export directory cannot be the project root "
                "or a location inside the assets directory."
            );
        }

        const fs::path frameworkExecutable =
            executablePath();

        const fs::path executableDirectory =
            frameworkExecutable.parent_path();

        const fs::path gamePlayerExecutable =
            executableDirectory / "sao1x-player.exe";

        if (!fs::exists(gamePlayerExecutable) ||
            !fs::is_regular_file(gamePlayerExecutable))
        {
            throw std::runtime_error(
                "The Sao-1X game player executable is missing: " +
                gamePlayerExecutable.string()
            );
        }

        std::error_code error;

        fs::create_directories(outputDirectory, error);

        if (error)
        {
            throw std::runtime_error(
                "Could not create the export directory: " +
                error.message()
            );
        }

        std::cout << "Sao-1X Exporter\n";
        std::cout << "Target: Windows 64-bit Modern\n";
        std::cout << "Game: " << gameName << '\n';
        std::cout << "Project: " << project.string() << '\n';
        std::cout << "Output: " << outputDirectory.string() << "\n\n";

        copyFile(
            gamePlayerExecutable,
            outputDirectory / (gameName + ".exe")
        );

        copyFile(
            mainScript,
            outputDirectory / "main.lua"
        );

        copyAssets(project, outputDirectory);

        copyRuntimeDependencies(
            executableDirectory,
            outputDirectory
        );

        std::cout << "\nExport completed successfully.\n";
        std::cout
            << "Your standalone game is located at:\n"
            << outputDirectory.string()
            << '\n';

        return 0;
    }

    int handleExport(int argc, char* argv[])
    {
        fs::path projectDirectory = fs::current_path();
        fs::path outputDirectory;

        std::string target = "windows-64-bit-modern";
        std::string gameName;

        bool projectSpecified = false;

        for (int i = 2; i < argc; ++i)
        {
            const std::string argument = argv[i];

            if (argument == "--target")
            {
                if (++i >= argc)
                    throw std::runtime_error(
                        "--target requires a value."
                    );

                target = argv[i];
            }
            else if (argument == "--name")
            {
                if (++i >= argc)
                    throw std::runtime_error(
                        "--name requires a value."
                    );

                gameName = argv[i];
            }
            else if (argument == "--output")
            {
                if (++i >= argc)
                    throw std::runtime_error(
                        "--output requires a directory."
                    );

                outputDirectory = argv[i];
            }
            else if (argument == "--help")
            {
                printHelp();
                return 0;
            }
            else if (!argument.empty() && argument[0] == '-')
            {
                throw std::runtime_error(
                    "Unknown export option: " + argument
                );
            }
            else
            {
                if (projectSpecified)
                {
                    throw std::runtime_error(
                        "Only one project directory can be specified."
                    );
                }

                projectDirectory = argument;
                projectSpecified = true;
            }
        }

        return exportGame(
            projectDirectory,
            target,
            gameName,
            outputDirectory
        );
    }
}

int main(int argc, char* argv[])
{
    try
    {
        if (argc == 2)
        {
            const std::string argument = argv[1];

            if (argument == "--help" || argument == "-h")
            {
                printHelp();
                return 0;
            }

            if (argument == "--version" || argument == "-v")
            {
                std::cout << "Sao-1X " << SAO1X_VERSION << '\n';
                return 0;
            }
        }

        if (argc > 1)
        {
            const std::string command = argv[1];

            if (command == "export")
                return handleExport(argc, argv);

            if (command == "run")
            {
                if (argc > 3)
                {
                    std::cerr
                        << "Usage: sao1x run [path/to/main.lua]\n";
                    return 1;
                }

                const fs::path scriptPath =
                    argc == 3 ? argv[2] : "main.lua";

                return runGame(scriptPath);
            }

            if (!command.empty() && command[0] == '-')
            {
                std::cerr
                    << "Unknown option: " << command
                    << "\nUse sao1x --help for usage.\n";

                return 1;
            }

            if (argc > 2)
            {
                std::cerr
                    << "Usage: sao1x.exe [path/to/main.lua]\n";

                return 1;
            }

            return runGame(command);
        }

        return runGame("main.lua");
    }
    catch (const std::exception& exception)
    {
        std::cerr
            << "Sao-1X Error: "
            << exception.what()
            << '\n';

        return 1;
    }
}
