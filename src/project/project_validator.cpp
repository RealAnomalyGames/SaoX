
#include "sao/project/project_validator.hpp"

#include "sao/project/project_config.hpp"

#include <filesystem>

namespace Sao {

bool ProjectValidator::validate(
    const std::filesystem::path& root,
    std::vector<std::string>& errors
) const {
    errors.clear();

    if (!std::filesystem::is_directory(root)) {
        errors.push_back("Project directory does not exist.");
        return false;
    }

    if (!std::filesystem::is_regular_file(root / "proj.sxdata")) {
        errors.push_back("Missing proj.sxdata.");
    }

    if (!std::filesystem::is_directory(root / "assets")) {
        errors.push_back("Missing assets directory.");
    }

    const auto sceneRoot = root / "scene";

    if (!std::filesystem::is_directory(sceneRoot)) {
        errors.push_back("Missing scene directory.");
        return false;
    }

    const auto mainScene = sceneRoot / "main";

    if (!std::filesystem::is_directory(mainScene)) {
        errors.push_back("Missing entry scene: scene/main/.");
    }

    if (!std::filesystem::is_regular_file(
        mainScene / "main.sxs"
    )) {
        errors.push_back("Missing entry script: scene/main/main.sxs.");
    }

    for (const auto& entry :
        std::filesystem::directory_iterator(sceneRoot)) {

        if (!entry.is_directory()) {
            continue;
        }

        const auto script = entry.path() / "main.sxs";

        if (!std::filesystem::is_regular_file(script)) {
            errors.push_back(
                "Scene '" + entry.path().filename().string()
                + "' is missing main.sxs."
            );
        }
    }

    if (std::filesystem::is_regular_file(root / "proj.sxdata")) {
        ProjectConfig config;

        if (!config.load(root / "proj.sxdata")) {
            errors.push_back(config.error());
        }
        else {
            const char* requiredStrings[] = {
                "name", "version", "package_id"
            };

            for (const char* key : requiredStrings) {
                if (!config.has(key) ||
                    config.getString(key).empty()) {
                    errors.push_back(
                        std::string("Missing or invalid property: ") + key
                    );
                }
            }

            const char* requiredNumbers[] = {
                "window_width", "window_height", "max_fps"
            };

            for (const char* key : requiredNumbers) {
                if (!config.has(key) ||
                    config.getInteger(key, -1) <= 0) {
                    errors.push_back(
                        std::string("Missing or invalid property: ") + key
                    );
                }
            }
        }
    }

    return errors.empty();
}

}
