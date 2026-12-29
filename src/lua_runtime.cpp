#include "lua_runtime.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <utility>

LuaRuntime::LuaRuntime(GameConfig& config, Engine& engine)
    : config_(config), engine_(engine)
{
}

LuaRuntime::~LuaRuntime()
{
    if (state_)
    {
        auto release = [&](auto& callbacks)
        {
            for (const auto& entry : callbacks)
                luaL_unref(state_, LUA_REGISTRYINDEX, entry.second);
        };

        release(objectCreateCallbacks_);
        release(objectDestroyCallbacks_);
        release(objectUpdateCallbacks_);
        release(objectKeyCallbacks_);
        release(objectMouseCallbacks_);
        release(collisionCallbacks_);
        release(sceneEnterCallbacks_);

        lua_close(state_);
        state_ = nullptr;
    }

    for (auto& entry : imageCache_)
    {
        if (entry.second)
            SDL_DestroyTexture(entry.second);
    }
}

LuaRuntime* LuaRuntime::getRuntime(lua_State* state)
{
    return static_cast<LuaRuntime*>(
        lua_touserdata(state, lua_upvalueindex(1))
    );
}

bool LuaRuntime::initialize()
{
    state_ = luaL_newstate();

    if (!state_)
    {
        std::cerr << "Sao-1X: Failed to create Lua state.\n";
        return false;
    }

    luaL_openlibs(state_);

    registerGameFunctions();
    registerObjectFunctions();
    registerSceneFunctions();
    registerInputFunctions();

    return true;
}

void LuaRuntime::registerGameFunctions()
{
    lua_newtable(state_);

    auto add = [&](const char* name, lua_CFunction function)
    {
        lua_pushlightuserdata(state_, this);
        lua_pushcclosure(state_, function, 1);
        lua_setfield(state_, -2, name);
    };

    add("width", setWidth);
    add("height", setHeight);
    add("framerate", setFramerate);
    add("wait", waitFrames);
    add("end", endGame);

    lua_setglobal(state_, "game");
}

void LuaRuntime::registerObjectFunctions()
{
    lua_newtable(state_);

    auto add = [&](const char* name, lua_CFunction function)
    {
        lua_pushlightuserdata(state_, this);
        lua_pushcclosure(state_, function, 1);
        lua_setfield(state_, -2, name);
    };

    add("create_type", createObjectType);
    add("set_image", setObjectImage);
    add("spawn", spawnObject);
    add("destroy", destroyObject);

    add("move", moveObject);
    add("move_horizontal", moveHorizontal);
    add("move_vertical", moveVertical);
    add("reverse_horizontal", reverseHorizontal);
    add("reverse_vertical", reverseVertical);
    add("set_position", setPosition);
    add("set_random_position", setRandomPosition);

    add("on_create", registerObjectCreate);
    add("on_destroy", registerObjectDestroy);
    add("on_update", registerObjectUpdate);
    add("on_collision", registerCollision);
    add("on_key_held", registerKeyHeld);
    add("on_mouse_click", registerMouseClick);

    lua_setglobal(state_, "object");
}

void LuaRuntime::registerSceneFunctions()
{
    lua_newtable(state_);

    auto add = [&](const char* name, lua_CFunction function)
    {
        lua_pushlightuserdata(state_, this);
        lua_pushcclosure(state_, function, 1);
        lua_setfield(state_, -2, name);
    };

    add("create", createScene);
    add("set_background", setSceneBackground);
    add("change", changeScene);
    add("on_enter", registerSceneEnter);

    lua_setglobal(state_, "scene");
}

void LuaRuntime::registerInputFunctions()
{
    lua_newtable(state_);

    auto add = [&](const char* name, lua_CFunction function)
    {
        lua_pushlightuserdata(state_, this);
        lua_pushcclosure(state_, function, 1);
        lua_setfield(state_, -2, name);
    };

    add("key_down", keyDown);
    add("mouse_down", mouseDown);
    add("mouse_x", mouseX);
    add("mouse_y", mouseY);

    lua_setglobal(state_, "input");
}

int LuaRuntime::setWidth(lua_State* state)
{
    auto* runtime = getRuntime(state);
    int value = static_cast<int>(luaL_checkinteger(state, 1));

    if (value < 1 || value > 16384)
        return luaL_error(state, "Invalid game width.");

    runtime->config_.width = value;
    runtime->engine_.setWidth(value);
    return 0;
}

int LuaRuntime::setHeight(lua_State* state)
{
    auto* runtime = getRuntime(state);
    int value = static_cast<int>(luaL_checkinteger(state, 1));

    if (value < 1 || value > 16384)
        return luaL_error(state, "Invalid game height.");

    runtime->config_.height = value;
    runtime->engine_.setHeight(value);
    return 0;
}

int LuaRuntime::setFramerate(lua_State* state)
{
    auto* runtime = getRuntime(state);
    int value = static_cast<int>(luaL_checkinteger(state, 1));

    if (value < 1 || value > 1000)
        return luaL_error(state, "Invalid game framerate.");

    runtime->config_.framerate = value;
    runtime->engine_.setFramerate(value);
    return 0;
}

SDL_Texture* LuaRuntime::loadImage(const std::string& path)
{
    auto found = imageCache_.find(path);

    if (found != imageCache_.end())
        return found->second;

    SDL_Texture* texture = IMG_LoadTexture(
        engine_.renderer(),
        path.c_str()
    );

    if (!texture)
    {
        std::cerr << "Sao-1X: Failed to load image "
                  << path << ": " << SDL_GetError() << '\n';
        return nullptr;
    }

    imageCache_[path] = texture;
    return texture;
}

int LuaRuntime::createObjectType(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* name = luaL_checkstring(state, 1);

    if (runtime->objectTypes_.count(name))
        return luaL_error(state, "Object type already exists.");

    ObjectType type;
    type.name = name;

    runtime->objectTypes_.emplace(name, std::move(type));
    return 0;
}

int LuaRuntime::setObjectImage(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);
    const char* path = luaL_checkstring(state, 2);

    auto found = runtime->objectTypes_.find(typeName);

    if (found == runtime->objectTypes_.end())
        return luaL_error(state, "Object type does not exist.");

    SDL_Texture* texture = runtime->loadImage(path);

    if (!texture)
        return luaL_error(state, "Could not load object image.");

    found->second.image = texture;
    return 0;
}

void LuaRuntime::callCallback(int reference)
{
    if (!state_ || reference == LUA_NOREF)
        return;

    lua_rawgeti(state_, LUA_REGISTRYINDEX, reference);

    if (lua_pcall(state_, 0, 0, 0) != LUA_OK)
    {
        std::cerr << "Sao-1X Lua Callback Error: "
                  << lua_tostring(state_, -1) << '\n';
        lua_pop(state_, 1);
    }
}

void LuaRuntime::callObjectCallback(
    int reference,
    ObjectInstance* instance
)
{
    if (!state_ || reference == LUA_NOREF || !instance)
        return;

    lua_rawgeti(state_, LUA_REGISTRYINDEX, reference);

    // The callback receives a self table. It contains no public ID.
    lua_newtable(state_);

    lua_pushlightuserdata(state_, instance);
    lua_setfield(state_, -2, "_instance");

    lua_pushstring(state_, instance->type.c_str());
    lua_setfield(state_, -2, "type");

    lua_pushnumber(state_, instance->x);
    lua_setfield(state_, -2, "x");

    lua_pushnumber(state_, instance->y);
    lua_setfield(state_, -2, "y");

    if (lua_pcall(state_, 1, 0, 0) != LUA_OK)
    {
        std::cerr << "Sao-1X Lua Callback Error: "
                  << lua_tostring(state_, -1) << '\n';
        lua_pop(state_, 1);
    }
}

ObjectInstance* LuaRuntime::resolveObject(
    lua_State* state,
    int index
)
{
    auto* runtime = getRuntime(state);

    if (lua_istable(state, index))
    {
        lua_getfield(state, index, "_instance");

        auto* instance = static_cast<ObjectInstance*>(
            lua_touserdata(state, -1)
        );

        lua_pop(state, 1);
        return instance;
    }

    if (lua_isstring(state, index))
        return runtime->findFirstObject(lua_tostring(state, index));

    return nullptr;
}

ObjectInstance* LuaRuntime::findFirstObject(const std::string& type)
{
    for (auto& instance : objects_)
    {
        if (!instance.destroyed && instance.type == type)
            return &instance;
    }

    return nullptr;
}

int LuaRuntime::spawnObject(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* type = luaL_checkstring(state, 1);
    float x = static_cast<float>(luaL_checknumber(state, 2));
    float y = static_cast<float>(luaL_checknumber(state, 3));

    if (!runtime->objectTypes_.count(type))
        return luaL_error(state, "Object type does not exist.");

    if (runtime->currentScene_.empty())
        return luaL_error(state, "No active scene.");

    runtime->objects_.push_back({
        type, x, y
    });

    ObjectInstance* instance = &runtime->objects_.back();

    auto image = runtime->objectTypes_[type].image;

    if (image)
    {
        SDL_GetTextureSize(
            image,
            &instance->width,
            &instance->height
        );
    }

    auto callback = runtime->objectCreateCallbacks_.find(type);

    if (callback != runtime->objectCreateCallbacks_.end())
        runtime->callObjectCallback(callback->second, instance);

    return 0;
}

void LuaRuntime::destroyInstance(ObjectInstance* instance)
{
    if (!instance || instance->destroyed)
        return;

    instance->destroyed = true;

    auto callback = objectDestroyCallbacks_.find(instance->type);

    if (callback != objectDestroyCallbacks_.end())
        callObjectCallback(callback->second, instance);
}

int LuaRuntime::destroyObject(lua_State* state)
{
    auto* runtime = getRuntime(state);

    if (lua_istable(state, 1))
    {
        runtime->destroyInstance(runtime->resolveObject(state, 1));
    }
    else
    {
        const char* type = luaL_checkstring(state, 1);

        for (auto& instance : runtime->objects_)
        {
            if (instance.type == type && !instance.destroyed)
                runtime->destroyInstance(&instance);
        }
    }

    return 0;
}

int LuaRuntime::moveObject(lua_State* state)
{
    auto* runtime = getRuntime(state);

    ObjectInstance* instance = runtime->resolveObject(state, 1);

    float x = static_cast<float>(luaL_checknumber(state, 2));
    float y = static_cast<float>(luaL_checknumber(state, 3));

    if (lua_istable(state, 1))
    {
        if (instance && !instance->destroyed)
        {
            instance->x += x;
            instance->y += y;
        }
    }
    else
    {
        const char* type = luaL_checkstring(state, 1);

        for (auto& object : runtime->objects_)
        {
            if (object.type == type && !object.destroyed)
            {
                object.x += x;
                object.y += y;
            }
        }
    }

    return 0;
}

int LuaRuntime::moveHorizontal(lua_State* state)
{
    auto* runtime = getRuntime(state);
    float amount = static_cast<float>(luaL_checknumber(state, 2));

    if (lua_istable(state, 1))
    {
        auto* instance = runtime->resolveObject(state, 1);

        if (instance && !instance->destroyed)
            instance->x += amount;
    }
    else
    {
        const char* type = luaL_checkstring(state, 1);

        for (auto& instance : runtime->objects_)
            if (instance.type == type && !instance.destroyed)
                instance.x += amount;
    }

    return 0;
}

int LuaRuntime::moveVertical(lua_State* state)
{
    auto* runtime = getRuntime(state);
    float amount = static_cast<float>(luaL_checknumber(state, 2));

    if (lua_istable(state, 1))
    {
        auto* instance = runtime->resolveObject(state, 1);

        if (instance && !instance->destroyed)
            instance->y += amount;
    }
    else
    {
        const char* type = luaL_checkstring(state, 1);

        for (auto& instance : runtime->objects_)
            if (instance.type == type && !instance.destroyed)
                instance.y += amount;
    }

    return 0;
}

int LuaRuntime::reverseHorizontal(lua_State* state)
{
    auto* runtime = getRuntime(state);

    if (lua_istable(state, 1))
    {
        auto* instance = runtime->resolveObject(state, 1);
        if (instance)
            instance->horizontalDirection *= -1.0f;
    }
    else
    {
        const char* type = luaL_checkstring(state, 1);

        for (auto& instance : runtime->objects_)
            if (instance.type == type)
                instance.horizontalDirection *= -1.0f;
    }

    return 0;
}

int LuaRuntime::reverseVertical(lua_State* state)
{
    auto* runtime = getRuntime(state);

    if (lua_istable(state, 1))
    {
        auto* instance = runtime->resolveObject(state, 1);
        if (instance)
            instance->verticalDirection *= -1.0f;
    }
    else
    {
        const char* type = luaL_checkstring(state, 1);

        for (auto& instance : runtime->objects_)
            if (instance.type == type)
                instance.verticalDirection *= -1.0f;
    }

    return 0;
}

int LuaRuntime::setPosition(lua_State* state)
{
    auto* runtime = getRuntime(state);

    float x = static_cast<float>(luaL_checknumber(state, 2));
    float y = static_cast<float>(luaL_checknumber(state, 3));

    if (lua_istable(state, 1))
    {
        auto* instance = runtime->resolveObject(state, 1);

        if (instance && !instance->destroyed)
        {
            instance->x = x;
            instance->y = y;
        }
    }
    else
    {
        const char* type = luaL_checkstring(state, 1);

        for (auto& instance : runtime->objects_)
        {
            if (instance.type == type && !instance.destroyed)
            {
                instance.x = x;
                instance.y = y;
            }
        }
    }

    return 0;
}

int LuaRuntime::setRandomPosition(lua_State* state)
{
    auto* runtime = getRuntime(state);

    auto randomize = [&](ObjectInstance& instance)
    {
        instance.x = static_cast<float>(
            std::rand() % std::max(1, runtime->config_.width)
        );

        instance.y = static_cast<float>(
            std::rand() % std::max(1, runtime->config_.height)
        );
    };

    if (lua_istable(state, 1))
    {
        auto* instance = runtime->resolveObject(state, 1);
        if (instance && !instance->destroyed)
            randomize(*instance);
    }
    else
    {
        const char* type = luaL_checkstring(state, 1);

        for (auto& instance : runtime->objects_)
            if (instance.type == type && !instance.destroyed)
                randomize(instance);
    }

    return 0;
}

static void registerCallback(
    lua_State* state,
    std::unordered_map<std::string, int>& callbacks,
    const std::string& key,
    int functionIndex
)
{
    auto existing = callbacks.find(key);

    if (existing != callbacks.end())
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);

    lua_pushvalue(state, functionIndex);
    callbacks[key] = luaL_ref(state, LUA_REGISTRYINDEX);
}

int LuaRuntime::registerObjectCreate(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* type = luaL_checkstring(state, 1);
    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(type))
        return luaL_error(state, "Unknown object type.");

    registerCallback(
        state,
        runtime->objectCreateCallbacks_,
        type,
        2
    );

    return 0;
}

int LuaRuntime::registerObjectDestroy(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* type = luaL_checkstring(state, 1);
    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(type))
        return luaL_error(state, "Unknown object type.");

    registerCallback(
        state,
        runtime->objectDestroyCallbacks_,
        type,
        2
    );

    return 0;
}

int LuaRuntime::registerObjectUpdate(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* type = luaL_checkstring(state, 1);
    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(type))
        return luaL_error(state, "Unknown object type.");

    registerCallback(
        state,
        runtime->objectUpdateCallbacks_,
        type,
        2
    );

    return 0;
}

int LuaRuntime::registerCollision(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* first = luaL_checkstring(state, 1);
    const char* second = luaL_checkstring(state, 2);

    luaL_checktype(state, 3, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(first) ||
        !runtime->objectTypes_.count(second))
    {
        return luaL_error(state, "Unknown collision object type.");
    }

    std::string key = std::string(first) + "|" + second;

    registerCallback(
        state,
        runtime->collisionCallbacks_,
        key,
        3
    );

    return 0;
}

int LuaRuntime::registerKeyHeld(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* type = luaL_checkstring(state, 1);
    const char* key = luaL_checkstring(state, 2);

    luaL_checktype(state, 3, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(type))
        return luaL_error(state, "Unknown object type.");

    std::string callbackKey = std::string(type) + "|" + key;

    registerCallback(
        state,
        runtime->objectKeyCallbacks_,
        callbackKey,
        3
    );

    return 0;
}

int LuaRuntime::registerMouseClick(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* type = luaL_checkstring(state, 1);
    const char* button = luaL_checkstring(state, 2);

    luaL_checktype(state, 3, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(type))
        return luaL_error(state, "Unknown object type.");

    std::string callbackKey =
        std::string(type) + "|" + button;

    registerCallback(
        state,
        runtime->objectMouseCallbacks_,
        callbackKey,
        3
    );

    return 0;
}

int LuaRuntime::keyDown(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* key = luaL_checkstring(state, 1);

    SDL_Scancode code = SDL_GetScancodeFromName(key);

    lua_pushboolean(
        state,
        code != SDL_SCANCODE_UNKNOWN &&
        runtime->engine_.keyDown(code)
    );

    return 1;
}

int LuaRuntime::mouseDown(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* button = luaL_checkstring(state, 1);

    Uint8 code = SDL_BUTTON_LEFT;

    if (std::string(button) == "right")
        code = SDL_BUTTON_RIGHT;
    else if (std::string(button) == "middle")
        code = SDL_BUTTON_MIDDLE;

    lua_pushboolean(state, runtime->engine_.mouseDown(code));
    return 1;
}

int LuaRuntime::mouseX(lua_State* state)
{
    auto* runtime = getRuntime(state);
    float x = 0.0f;
    float y = 0.0f;

    runtime->engine_.mousePosition(x, y);

    lua_pushnumber(state, x);
    return 1;
}

int LuaRuntime::mouseY(lua_State* state)
{
    auto* runtime = getRuntime(state);
    float x = 0.0f;
    float y = 0.0f;

    runtime->engine_.mousePosition(x, y);

    lua_pushnumber(state, y);
    return 1;
}

int LuaRuntime::createScene(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* name = luaL_checkstring(state, 1);

    if (runtime->scenes_.count(name))
        return luaL_error(state, "Scene already exists.");

    SceneData scene;
    scene.name = name;

    runtime->scenes_.emplace(name, std::move(scene));
    return 0;
}

int LuaRuntime::setSceneBackground(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* name = luaL_checkstring(state, 1);
    const char* path = luaL_checkstring(state, 2);

    auto found = runtime->scenes_.find(name);

    if (found == runtime->scenes_.end())
        return luaL_error(state, "Scene does not exist.");

    SDL_Texture* texture = runtime->loadImage(path);

    if (!texture)
        return luaL_error(state, "Could not load scene background.");

    found->second.background = texture;
    return 0;
}

int LuaRuntime::changeScene(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* name = luaL_checkstring(state, 1);

    if (!runtime->scenes_.count(name))
        return luaL_error(state, "Scene does not exist.");

    for (auto& instance : runtime->objects_)
        runtime->destroyInstance(&instance);

    runtime->objects_.clear();
    runtime->currentScene_ = name;

    auto callback = runtime->sceneEnterCallbacks_.find(name);

    if (callback != runtime->sceneEnterCallbacks_.end())
        runtime->callCallback(callback->second);

    return 0;
}

int LuaRuntime::registerSceneEnter(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* name = luaL_checkstring(state, 1);
    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->scenes_.count(name))
        return luaL_error(state, "Scene does not exist.");

    registerCallback(
        state,
        runtime->sceneEnterCallbacks_,
        name,
        2
    );

    return 0;
}

int LuaRuntime::waitFrames(lua_State* state)
{
    luaL_checkinteger(state, 1);

    // game.wait is reserved for the callback coroutine scheduler.
    // It must not block the SDL event loop.
    return luaL_error(
        state,
        "game.wait requires the callback coroutine scheduler."
    );
}

int LuaRuntime::endGame(lua_State* state)
{
    auto* runtime = getRuntime(state);
    runtime->running_ = false;
    return 0;
}

void LuaRuntime::processCollisions()
{
    for (auto first = objects_.begin(); first != objects_.end(); ++first)
    {
        if (first->destroyed)
            continue;

        for (auto second = std::next(first);
             second != objects_.end();
             ++second)
        {
            if (second->destroyed)
                continue;

            const bool overlap =
                first->x < second->x + second->width &&
                first->x + first->width > second->x &&
                first->y < second->y + second->height &&
                first->y + first->height > second->y;

            if (!overlap)
                continue;

            const std::string forward =
                first->type + "|" + second->type;

            const std::string reverse =
                second->type + "|" + first->type;

            auto callback = collisionCallbacks_.find(forward);

            if (callback != collisionCallbacks_.end())
            {
                callObjectCallback(callback->second, &*first);
            }
            else
            {
                callback = collisionCallbacks_.find(reverse);

                if (callback != collisionCallbacks_.end())
                    callObjectCallback(callback->second, &*second);
            }
        }
    }
}

void LuaRuntime::processKeyboard()
{
    for (auto& instance : objects_)
    {
        if (instance.destroyed)
            continue;

        for (const auto& entry : objectKeyCallbacks_)
        {
            const std::string prefix = instance.type + "|";

            if (entry.first.rfind(prefix, 0) != 0)
                continue;

            const std::string key = entry.first.substr(prefix.size());
            SDL_Scancode code = SDL_GetScancodeFromName(key.c_str());

            if (code != SDL_SCANCODE_UNKNOWN &&
                engine_.keyDown(code))
            {
                callObjectCallback(entry.second, &instance);
            }
        }
    }
}

void LuaRuntime::processMouse()
{
    float x = 0.0f;
    float y = 0.0f;

    engine_.mousePosition(x, y);

    const bool left = engine_.mouseDown(SDL_BUTTON_LEFT);
    const bool right = engine_.mouseDown(SDL_BUTTON_RIGHT);

    const bool leftPressed = left && !previousLeftMouse_;
    const bool rightPressed = right && !previousRightMouse_;

    for (auto& instance : objects_)
    {
        if (instance.destroyed)
            continue;

        const bool inside =
            x >= instance.x &&
            x <= instance.x + instance.width &&
            y >= instance.y &&
            y <= instance.y + instance.height;

        if (!inside)
            continue;

        if (leftPressed)
        {
            auto callback = objectMouseCallbacks_.find(
                instance.type + "|left"
            );

            if (callback != objectMouseCallbacks_.end())
                callObjectCallback(callback->second, &instance);
        }

        if (rightPressed)
        {
            auto callback = objectMouseCallbacks_.find(
                instance.type + "|right"
            );

            if (callback != objectMouseCallbacks_.end())
                callObjectCallback(callback->second, &instance);
        }
    }

    previousMouseX_ = x;
    previousMouseY_ = y;
    previousLeftMouse_ = left;
    previousRightMouse_ = right;
}

void LuaRuntime::update()
{
    if (!running_)
        return;

    ++frameCounter_;

    processKeyboard();
    processMouse();

    std::vector<ObjectInstance*> snapshot;

    for (auto& instance : objects_)
        if (!instance.destroyed)
            snapshot.push_back(&instance);

    for (ObjectInstance* instance : snapshot)
    {
        if (!instance || instance->destroyed)
            continue;

        auto callback = objectUpdateCallbacks_.find(instance->type);

        if (callback != objectUpdateCallbacks_.end())
            callObjectCallback(callback->second, instance);
    }

    processCollisions();

    for (auto iterator = objects_.begin(); iterator != objects_.end();)
    {
        if (iterator->destroyed)
            iterator = objects_.erase(iterator);
        else
            ++iterator;
    }
}

void LuaRuntime::render(
    SDL_Renderer* renderer,
    int width,
    int height
)
{
    if (currentScene_.empty())
        return;

    auto scene = scenes_.find(currentScene_);

    if (scene == scenes_.end())
        return;

    if (scene->second.background)
    {
        SDL_FRect destination{
            0.0f,
            0.0f,
            static_cast<float>(width),
            static_cast<float>(height)
        };

        SDL_RenderTexture(
            renderer,
            scene->second.background,
            nullptr,
            &destination
        );
    }

    for (const auto& instance : objects_)
    {
        if (instance.destroyed)
            continue;

        auto type = objectTypes_.find(instance.type);

        if (type == objectTypes_.end() || !type->second.image)
            continue;

        SDL_FRect destination{
            instance.x,
            instance.y,
            instance.width,
            instance.height
        };

        SDL_RenderTexture(
            renderer,
            type->second.image,
            nullptr,
            &destination
        );
    }
}

bool LuaRuntime::runFile(const std::string& filename)
{
    if (!state_)
        return false;

    if (luaL_dofile(state_, filename.c_str()) != LUA_OK)
    {
        std::cerr << "\nSao-1X Lua Error:\n"
                  << lua_tostring(state_, -1) << '\n';

        lua_pop(state_, 1);
        return false;
    }

    return true;
}
