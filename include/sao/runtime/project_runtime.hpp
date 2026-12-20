#pragma once

#include "sao/project/project.hpp"
#include "sao/script/runtime.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Sao {

struct RuntimeError {
    std::string source;
    std::string message;
};

struct ObjectInstanceInfo {
    std::uint64_t id = 0;
    std::string definition;
    bool clone = false;
    bool alive = true;
};

// Owns the active scene, its script sessions, and object instances.
// Call update() from the future game loop and forward input through the
// dispatch methods. It intentionally contains no renderer or OS input code.
class ProjectRuntime {
public:
    ProjectRuntime();
    ~ProjectRuntime();

    ProjectRuntime(const ProjectRuntime&) = delete;
    ProjectRuntime& operator=(const ProjectRuntime&) = delete;

    bool start(const Project& project, std::vector<RuntimeError>& errors);
    void stop();
    void update(double deltaSeconds);

    bool changeScene(const std::string& sceneName, std::vector<RuntimeError>& errors);
    bool pauseTo(const std::string& sceneName, std::vector<RuntimeError>& errors);
    bool prevScene(std::vector<RuntimeError>& errors);

    std::uint64_t cloneObject(const std::string& objectName,
                             std::vector<RuntimeError>& errors);
    bool destroyObject(std::uint64_t instanceId);
    bool destroyCurrentObject();

    void dispatchKeyPressed(const std::string& key);
    void dispatchClick();
    void broadcast(const std::string& message);

    bool isRunning() const;
    bool isPaused() const;
    bool shouldExit() const;
    const std::string& activeSceneName() const;
    double sceneTimer() const;
    void resetSceneTimer();
    void registerSceneTimerThreshold(double seconds);
    void requestExit();
    std::vector<ObjectInstanceInfo> objects() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

}
