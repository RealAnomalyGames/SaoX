#include "sao/Project.hpp"

#include <iostream>
#include <filesystem>

int main() {
    int failures = 0;

    auto check = [&](bool condition, const char* name) {
        if (condition) {
            std::cout << "[PASS] " << name << '\n';
        }
        else {
            std::cerr << "[FAIL] " << name << '\n';
            ++failures;
        }
    };

    Sao::Project project;

    check(
        !project.load("nonexistent_sao_project"),
        "Reject nonexistent project"
    );

    check(
        !project.isLoaded(),
        "Project remains unloaded after failure"
    );

    std::cout << "\nFailures: " << failures << '\n';

    return failures == 0 ? 0 : 1;
}
