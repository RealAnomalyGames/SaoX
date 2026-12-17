
#pragma once

#include "sao/project/project.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace Sao {

class ProjectLoader {
public:
    ProjectLoader() = default;
    ~ProjectLoader();

    ProjectLoader(const ProjectLoader&) = delete;
    ProjectLoader& operator=(const ProjectLoader&) = delete;

    bool load(
        const std::filesystem::path& path,
        Project& project,
        std::vector<std::string>& errors
    );

private:
    std::filesystem::path temporaryDirectory;

    bool extractArchive(
        const std::filesystem::path& archive,
        std::filesystem::path& root,
        std::vector<std::string>& errors
    );

    void clearTemporaryDirectory();
};

}
