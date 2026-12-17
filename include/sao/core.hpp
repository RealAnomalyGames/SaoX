#pragma once

#include <string>

namespace Sao
{
    class Core
    {
    public:
        static bool Initialize();
        static void Shutdown();

        static bool IsInitialized();

        static const std::string& GetVersion();
        static const std::string& GetName();

    private:
        static bool initialized;
        static std::string version;
        static std::string name;
    };
}
