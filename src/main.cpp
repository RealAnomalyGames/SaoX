#include "sao/core.hpp"
#include "sao/version.hpp"

#include <iostream>

int main() {
    std::cout << SAO_FRAMEWORK_NAME
              << " v" << SAO_VERSION_STRING << '\n';

    Sao::Core framework;

    if (!framework.initialize()) {
        std::cerr << "Failed to initialize Sao-1X.\n";
        return 1;
    }

    std::cout << "Framework initialized successfully.\n";

    framework.shutdown();

    return 0;
}
