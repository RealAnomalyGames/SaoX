#include "sao/runtime/project_runtime.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <iostream>
#include <unordered_map>
#include <utility>

namespace Sao {
namespace {

void appendErrors(const std::string& source,
                  const std::vector<ScriptError>& scriptErrors,
                  std::vector<RuntimeError>& errors) {
    for (const auto& error : scriptErrors)
        errors.push_back({ source, error.toString() });
}

}

struct ProjectRuntime::Impl {
    struct ObjectInstance {
        ObjectInstanceInfo info;
        std::unique_ptr<ScriptEngine> script;
    };

    struct SceneState {
        const Scene* definition = nullptr;
        std::unique_ptr<ScriptEngine> mainScript;
        std::vector<ObjectInstance> objects;
        double timer = 0.0;
        std::vector<double> timerThresholds;
        std::vector<double> timerThresholdsFired;
        bool started = false;
    };

    const Project* project = nullptr;
    SceneState active;
    std::vector<SceneState> paused;
    std::uint64_t nextObjectId = 1;
    std::uint64_t currentObjectId = 0;
    bool running = false;
    bool exitRequested = false;
    ProjectRuntime* facade = nullptr;

    ScriptHost makeHost(std::uint64_t objectId) {
        ScriptHost host;
        host.changeScene = [this](const std::string& name) {
            std::vector<RuntimeError> errors;
            if (facade && !facade->changeScene(name, errors))
                for (const auto& error : errors) std::cerr << error.message << '\n';
        };
        host.pauseTo = [this](const std::string& name) {
            std::vector<RuntimeError> errors;
            if (facade && !facade->pauseTo(name, errors))
                for (const auto& error : errors) std::cerr << error.message << '\n';
        };
        host.prevScene = [this]() {
            std::vector<RuntimeError> errors;
            if (facade && !facade->prevScene(errors))
                for (const auto& error : errors) std::cerr << error.message << '\n';
        };
        host.sceneTimer = [this]() { return active.timer; };
        host.resetSceneTimer = [this]() { active.timer = 0.0; active.timerThresholdsFired.clear(); };
        host.cloneObject = [this](const std::string& name) {
            std::vector<RuntimeError> errors;
            if (facade && facade->cloneObject(name, errors) == 0)
                for (const auto& error : errors) std::cerr << error.message << '\n';
        };
        host.destroyCurrentObject = [this, objectId]() {
            if (objectId == 0) return;
            for (auto& item : active.objects) {
                if (item.info.id == objectId && item.info.alive) {
                    item.info.alive = false;
                    item.script.reset();
                    break;
                }
            }
        };
        host.broadcast = [this](const std::string& message) {
            if (facade) facade->broadcast(message);
        };
        host.requestExit = [this]() { exitRequested = true; };
        return host;
    }

    const Scene* findScene(const std::string& name) const {
        if (!project) return nullptr;
        for (const auto& scene : project->scenes)
            if (scene.name == name) return &scene;
        return nullptr;
    }

    const ObjectScript* findObject(const Scene& scene,
                                   const std::string& name) const {
        for (const auto& object : scene.objectScripts)
            if (object.name == name) return &object;
        return nullptr;
    }

    bool startObject(SceneState& state, const ObjectScript& definition,
                     bool clone, std::vector<RuntimeError>& errors) {
        ObjectInstance instance;
        instance.info.id = nextObjectId++;
        instance.info.definition = definition.name;
        instance.info.clone = clone;
        instance.script = std::make_unique<ScriptEngine>();
        instance.script->setHost(makeHost(instance.info.id));
        std::vector<ScriptError> scriptErrors;
        if (!instance.script->loadFile(definition.path, scriptErrors) ||
            !instance.script->run(scriptErrors)) {
            appendErrors(definition.path.string(), scriptErrors, errors);
            return false;
        }
        if (clone && instance.script->hasFunction("onClone")) {
            if (!instance.script->invokeFunction("onClone", {}, scriptErrors)) {
                appendErrors(definition.path.string(), scriptErrors, errors);
                return false;
            }
        }
        state.objects.push_back(std::move(instance));
        return true;
    }

    bool enterScene(const Scene& scene, SceneState& destination,
                    std::vector<RuntimeError>& errors) {
        destination = SceneState{};
        destination.definition = &scene;
        destination.mainScript = std::make_unique<ScriptEngine>();
        destination.mainScript->setHost(makeHost(0));
        std::vector<ScriptError> scriptErrors;
        if (!destination.mainScript->loadFile(scene.mainScript, scriptErrors) ||
            !destination.mainScript->run(scriptErrors)) {
            appendErrors(scene.mainScript.string(), scriptErrors, errors);
            return false;
        }
        for (const auto& object : scene.objectScripts)
            if (!startObject(destination, object, false, errors)) return false;
        destination.started = true;
        return true;
    }

    template<typename F>
    void forEachScript(F&& callback) {
        if (active.mainScript) callback(*active.mainScript, 0);
        for (auto& object : active.objects)
            if (object.info.alive && object.script)
                callback(*object.script, object.info.id);
    }

    void invokeAll(const std::string& function,
                   const std::vector<ScriptArgument>& args = {}) {
        std::vector<ScriptError> ignored;
        forEachScript([&](ScriptEngine& script, std::uint64_t) {
            if (script.hasFunction(function))
                script.invokeFunction(function, args, ignored);
        });
    }
};

ProjectRuntime::ProjectRuntime() : impl(std::make_unique<Impl>()) {
    impl->facade = this;
}
ProjectRuntime::~ProjectRuntime() = default;

bool ProjectRuntime::start(const Project& project,
                           std::vector<RuntimeError>& errors) {
    stop();
    errors.clear();
    impl->project = &project;
    const Scene* entry = impl->findScene(project.entryScene);
    if (!entry) {
        errors.push_back({ "project", "Entry scene '" + project.entryScene + "' was not found." });
        return false;
    }
    if (!impl->enterScene(*entry, impl->active, errors)) return false;
    impl->running = true;
    impl->exitRequested = false;
    return true;
}

void ProjectRuntime::stop() {
    impl->active = Impl::SceneState{};
    impl->paused.clear();
    impl->project = nullptr;
    impl->currentObjectId = 0;
    impl->running = false;
    impl->exitRequested = false;
}

void ProjectRuntime::update(double deltaSeconds) {
    if (!impl->running || deltaSeconds < 0.0) return;
    const double previous = impl->active.timer;
    impl->active.timer += deltaSeconds;
    std::vector<ScriptError> ignored;
    for (double threshold : impl->active.timerThresholds) {
        if (previous < threshold && impl->active.timer >= threshold &&
            std::find(impl->active.timerThresholdsFired.begin(),
                      impl->active.timerThresholdsFired.end(), threshold) ==
                impl->active.timerThresholdsFired.end()) {
            impl->active.timerThresholdsFired.push_back(threshold);
            impl->invokeAll("sceneTimerG", { threshold });
        }
    }
}

bool ProjectRuntime::changeScene(const std::string& sceneName,
                                 std::vector<RuntimeError>& errors) {
    errors.clear();
    const Scene* scene = impl->findScene(sceneName);
    if (!scene) {
        errors.push_back({ "scene", "Scene '" + sceneName + "' does not exist." });
        return false;
    }
    Impl::SceneState next;
    if (!impl->enterScene(*scene, next, errors)) return false;
    impl->active = std::move(next);
    impl->currentObjectId = 0;
    return true;
}

bool ProjectRuntime::pauseTo(const std::string& sceneName,
                             std::vector<RuntimeError>& errors) {
    errors.clear();
    const Scene* scene = impl->findScene(sceneName);
    if (!scene) {
        errors.push_back({ "scene", "Scene '" + sceneName + "' does not exist." });
        return false;
    }
    Impl::SceneState next;
    if (!impl->enterScene(*scene, next, errors)) return false;
    impl->paused.push_back(std::move(impl->active));
    impl->active = std::move(next);
    impl->currentObjectId = 0;
    return true;
}

bool ProjectRuntime::prevScene(std::vector<RuntimeError>& errors) {
    errors.clear();
    if (impl->paused.empty()) {
        errors.push_back({ "scene", "There is no paused scene to resume." });
        return false;
    }
    impl->active = std::move(impl->paused.back());
    impl->paused.pop_back();
    impl->currentObjectId = 0;
    return true;
}

std::uint64_t ProjectRuntime::cloneObject(const std::string& objectName,
                                          std::vector<RuntimeError>& errors) {
    errors.clear();
    if (!impl->active.definition) {
        errors.push_back({ "object", "No active scene." });
        return 0;
    }
    const ObjectScript* definition = impl->findObject(*impl->active.definition, objectName);
    if (!definition) {
        errors.push_back({ "object", "Object '" + objectName + "' does not exist in the active scene." });
        return 0;
    }
    if (!impl->startObject(impl->active, *definition, true, errors)) return 0;
    return impl->active.objects.back().info.id;
}

bool ProjectRuntime::destroyObject(std::uint64_t instanceId) {
    for (auto& object : impl->active.objects) {
        if (object.info.id == instanceId && object.info.alive) {
            object.info.alive = false;
            object.script.reset();
            if (impl->currentObjectId == instanceId) impl->currentObjectId = 0;
            return true;
        }
    }
    return false;
}

bool ProjectRuntime::destroyCurrentObject() {
    return impl->currentObjectId != 0 && destroyObject(impl->currentObjectId);
}

void ProjectRuntime::dispatchKeyPressed(const std::string& key) {
    if (!impl->running) return;

    std::string normalizedKey = key;
    std::transform(normalizedKey.begin(), normalizedKey.end(), normalizedKey.begin(),
        [](unsigned char c) { return static_cast<char>(std::toupper(c)); });

    const std::string handlerName = "keyPressed@" + normalizedKey;
    std::vector<ScriptError> ignored;
    impl->forEachScript([&](ScriptEngine& script, std::uint64_t id) {
        if (script.hasFunction(handlerName)) {
            impl->currentObjectId = id;
            script.invokeFunction(handlerName, {}, ignored);
        }
    });
    impl->currentObjectId = 0;
}

void ProjectRuntime::dispatchClick() {
    if (!impl->running) return;
    impl->invokeAll("onClick");
}

void ProjectRuntime::broadcast(const std::string& message) {
    if (!impl->running) return;
    std::vector<ScriptError> ignored;
    impl->forEachScript([&](ScriptEngine& script, std::uint64_t) {
        if (script.hasFunction("onCall"))
            script.invokeFunction("onCall", { message }, ignored);
    });
}

bool ProjectRuntime::isRunning() const { return impl->running; }
bool ProjectRuntime::isPaused() const { return !impl->paused.empty(); }
bool ProjectRuntime::shouldExit() const { return impl->exitRequested; }
const std::string& ProjectRuntime::activeSceneName() const {
    static const std::string empty;
    return impl->active.definition ? impl->active.definition->name : empty;
}
double ProjectRuntime::sceneTimer() const { return impl->active.timer; }
void ProjectRuntime::resetSceneTimer() {
    impl->active.timer = 0.0;
    impl->active.timerThresholdsFired.clear();
}
void ProjectRuntime::registerSceneTimerThreshold(double seconds) {
    if (seconds < 0.0 || !impl->active.definition) return;
    if (std::find(impl->active.timerThresholds.begin(),
                  impl->active.timerThresholds.end(), seconds) ==
        impl->active.timerThresholds.end())
        impl->active.timerThresholds.push_back(seconds);
}
void ProjectRuntime::requestExit() { impl->exitRequested = true; }
std::vector<ObjectInstanceInfo> ProjectRuntime::objects() const {
    std::vector<ObjectInstanceInfo> result;
    for (const auto& object : impl->active.objects) result.push_back(object.info);
    return result;
}

} // namespace Sao
