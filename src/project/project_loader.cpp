
#include "sao/project/project_loader.hpp"

#include "sao/project/project_config.hpp"
#include "sao/project/project_validator.hpp"

#include "miniz.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>

namespace Sao {

ProjectLoader::~ProjectLoader() {
    clearTemporaryDirectory();
}

void ProjectLoader::clearTemporaryDirectory() {
    if (temporaryDirectory.empty()) {
        return;
    }

    std::error_code ec;
    std::filesystem::remove_all(temporaryDirectory, ec);
    temporaryDirectory.clear();
}

static bool safeArchivePath(
    const std::string& filename,
    std::filesystem::path& result
) {
    std::string normalized = filename;

    std::replace(
        normalized.begin(),
        normalized.end(),
        '\\',
        '/'
    );

    if (normalized.empty() ||
        normalized.front() == '/' ||
        normalized.find(':') != std::string::npos) {
        return false;
    }

    result = std::filesystem::u8path(normalized);

    if (result.is_absolute() || result.has_root_name()) {
        return false;
    }

    for (const auto& part : result) {
        if (part == ".." || part == ".") {
            return false;
        }
    }

    return true;
}

bool ProjectLoader::extractArchive(
    const std::filesystem::path& archive,
    std::filesystem::path& root,
    std::vector<std::string>& errors
) {
    mz_zip_archive zip{};
    
    if (!mz_zip_reader_init_file(
        &zip,
        archive.string().c_str(),
        0
    )) {
        errors.push_back("Unable to open project ZIP archive.");
        return false;
    }

    const auto stamp =
        std::chrono::steady_clock::now()
        .time_since_epoch().count();

    temporaryDirectory =
        std::filesystem::temp_directory_path()
        / "Sao1X"
        / ("Project_" + std::to_string(stamp));

    std::error_code ec;

    std::filesystem::create_directories(
        temporaryDirectory,
        ec
    );

    if (ec) {
        errors.push_back("Unable to create temporary project directory.");
        mz_zip_reader_end(&zip);
        return false;
    }

    bool success = true;

    const mz_uint count = mz_zip_reader_get_num_files(&zip);

    for (mz_uint i = 0; i < count; ++i) {
        mz_zip_archive_file_stat stat{};

        if (!mz_zip_reader_file_stat(&zip, i, &stat)) {
            errors.push_back("Unable to read ZIP file entry.");
            success = false;
            break;
        }

        std::filesystem::path relative;

        if (!safeArchivePath(stat.m_filename, relative)) {
            errors.push_back("Unsafe path detected in project archive.");
            success = false;
            break;
        }

        if (relative.empty()) {
            continue;
        }

        const auto destination = temporaryDirectory / relative;

        if (mz_zip_reader_is_file_a_directory(&zip, i)) {
            std::filesystem::create_directories(
                destination,
                ec
            );
        }
        else {
            std::filesystem::create_directories(
                destination.parent_path(),
                ec
            );

            if (!ec && !mz_zip_reader_extract_to_file(
                &zip,
                i,
                destination.string().c_str(),
                0
            )) {
                errors.push_back(
                    "Failed to extract: " + relative.string()
                );
                success = false;
                break;
            }
        }

        if (ec) {
            errors.push_back("Failed to create an archive directory.");
            success = false;
            break;
        }
    }

    mz_zip_reader_end(&zip);

    if (!success) {
        clearTemporaryDirectory();
        return false;
    }

    root = temporaryDirectory;

    if (!std::filesystem::exists(root / "proj.sxdata")) {
        std::vector<std::filesystem::path> directories;

        for (const auto& entry :
            std::filesystem::directory_iterator(root)) {

            if (entry.is_directory()) {
                directories.push_back(entry.path());
            }
        }

        if (directories.size() == 1 &&
            std::filesystem::exists(
                directories[0] / "proj.sxdata"
            )) {
            root = directories[0];
        }
    }

    return true;
}

bool ProjectLoader::load(
    const std::filesystem::path& path,
    Project& project,
    std::vector<std::string>& errors
) {
    errors.clear();
    project = Project{};

    clearTemporaryDirectory();

    std::error_code ec;

    if (!std::filesystem::exists(path, ec) || ec) {
        errors.push_back("Project path does not exist.");
        return false;
    }

    std::filesystem::path root;

    if (std::filesystem::is_directory(path)) {
        root = std::filesystem::absolute(path, ec);

        if (ec) {
            errors.push_back("Unable to resolve project directory.");
            return false;
        }
    }
    else if (std::filesystem::is_regular_file(path)) {
        if (!extractArchive(path, root, errors)) {
            return false;
        }
    }
    else {
        errors.push_back("Unsupported project path.");
        return false;
    }

    ProjectValidator validator;

    if (!validator.validate(root, errors)) {
        clearTemporaryDirectory();
        return false;
    }

    ProjectConfig config;

    if (!config.load(root / "proj.sxdata")) {
        errors.push_back(config.error());
        clearTemporaryDirectory();
        return false;
    }

    project.name = config.getString("name");
    project.version = config.getString("version");
    project.packageId = config.getString("package_id");

    project.windowWidth =
        static_cast<int>(config.getInteger("window_width"));

    project.windowHeight =
        static_cast<int>(config.getInteger("window_height"));

    project.maxFPS =
        static_cast<int>(config.getInteger("max_fps"));

    project.rootDirectory = root;

    const auto sceneRoot = root / "scene";

    for (const auto& entry :
        std::filesystem::directory_iterator(sceneRoot)) {

        if (!entry.is_directory()) {
            continue;
        }

        Scene scene;

        scene.name = entry.path().filename().string();
        scene.directory = entry.path();
        scene.mainScript = entry.path() / "main.sxs";

        for (const auto& script :
            std::filesystem::directory_iterator(entry.path())) {

            if (!script.is_regular_file()) {
                continue;
            }

            if (script.path().extension() != ".sxs") {
                continue;
            }

            if (script.path().filename() == "main.sxs") {
                continue;
            }

            ObjectScript objectScript;

            objectScript.name = script.path().stem().string();
            objectScript.path = script.path();

            scene.objectScripts.push_back(objectScript);
        }

        std::sort(
            scene.objectScripts.begin(),
            scene.objectScripts.end(),
            [](const ObjectScript& a, const ObjectScript& b) {
                return a.name < b.name;
            }
        );

        project.scenes.push_back(scene);
    }

    std::sort(
        project.scenes.begin(),
        project.scenes.end(),
        [](const Scene& a, const Scene& b) {
            return a.name < b.name;
        }
    );

    const auto assetRoot = root / "assets";

    for (const auto& entry :
        std::filesystem::recursive_directory_iterator(assetRoot)) {

        if (!entry.is_regular_file()) {
            continue;
        }

        Asset asset;

        asset.absolutePath = entry.path();

        asset.relativePath =
            std::filesystem::relative(
                entry.path(),
                assetRoot
            ).generic_string();

        project.assets.push_back(asset);
    }

    std::sort(
        project.assets.begin(),
        project.assets.end(),
        [](const Asset& a, const Asset& b) {
            return a.relativePath < b.relativePath;
        }
    );

    return true;
}

}
