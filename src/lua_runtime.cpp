#include "lua_runtime.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
#include <sstream>

namespace
{
    std::mt19937& randomGenerator()
    {
        static std::mt19937 generator(std::random_device{}());
        return generator;
    }

    std::string collisionKey(
        const ObjectInstance* first,
        const ObjectInstance* second
    )
    {
        std::ostringstream stream;
        stream << first << ':' << second;
        return stream.str();
    }

    std::string normalizeKey(const char* key)
    {
        std::string result = key ? key : "";

        std::transform(
            result.begin(),
            result.end(),
            result.begin(),
            [](unsigned char c)
            {
                return static_cast<char>(std::toupper(c));
            }
        );

        return result;
    }
}

LuaRuntime::LuaRuntime(GameConfig& config, Engine& engine)
    : config_(config), engine_(engine)
{
}

LuaRuntime::~LuaRuntime()
{
    if (state_)
    {
        auto unrefMap = [this](const auto& callbacks)
        {
            for (const auto& entry : callbacks)
            {
                if (entry.second != LUA_NOREF)
                    luaL_unref(state_, LUA_REGISTRYINDEX, entry.second);
            }
        };

        unrefMap(objectCreateCallbacks_);
        unrefMap(objectDestroyCallbacks_);
        unrefMap(objectUpdateCallbacks_);
        unrefMap(mouseClickCallbacks_);
        unrefMap(keyHeldCallbacks_);
        unrefMap(sceneEnterCallbacks_);
        unrefMap(collisionCallbacks_);

        if (startCallback_ != LUA_NOREF)
            luaL_unref(state_, LUA_REGISTRYINDEX, startCallback_);

        if (updateCallback_ != LUA_NOREF)
            luaL_unref(state_, LUA_REGISTRYINDEX, updateCallback_);
    }

    for (auto& entry : imageCache_)
    {
        if (entry.second)
            SDL_DestroyTexture(entry.second);
    }

    imageCache_.clear();

    if (state_)
    {
        lua_close(state_);
        state_ = nullptr;
        scriptThread_ = nullptr;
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

    std::cout << "Sao-1X: Lua runtime initialized.\n";
    return true;
}

// ------------------------------------------------------------
// API registration
// ------------------------------------------------------------

void LuaRuntime::registerGameFunctions()
{
    lua_newtable(state_);

    auto add = [this](const char* name, lua_CFunction function)
    {
        lua_pushlightuserdata(state_, this);
        lua_pushcclosure(state_, function, 1);
        lua_setfield(state_, -2, name);
    };

    add("width", setWidth);
    add("height", setHeight);
    add("framerate", setFramerate);
    add("on_start", registerStart);
    add("on_update", registerUpdate);
    add("wait", waitFrames);
    add("end", endGame);

    lua_setglobal(state_, "game");
}

void LuaRuntime::registerObjectFunctions()
{
    lua_newtable(state_);

    auto add = [this](const char* name, lua_CFunction function)
    {
        lua_pushlightuserdata(state_, this);
        lua_pushcclosure(state_, function, 1);
        lua_setfield(state_, -2, name);
    };

    add("create_type", createObjectType);
    add("set_image", setObjectImage);
    add("spawn", spawnObject);

    add("on_create", registerObjectCreate);
    add("on_destroy", registerObjectDestroy);
    add("on_update", registerObjectUpdate);
    add("on_collision", registerObjectCollision);
    add("on_mouse_click", registerMouseClick);
    add("on_key_held", registerKeyHeld);

    add("move", moveObject);
    add("move_horizontal", moveHorizontal);
    add("move_vertical", moveVertical);
    add("reverse_horizontal", reverseHorizontal);
    add("reverse_vertical", reverseVertical);

    add("set_position", setObjectPosition);
    add("get_position", getObjectPosition);
    add("set_random_position", setRandomPosition);
    add("destroy", destroyObject);
    add("set_size", setObjectSize);
    add("collides", checkCollision);

    lua_setglobal(state_, "object");
}

void LuaRuntime::registerSceneFunctions()
{
    lua_newtable(state_);

    auto add = [this](const char* name, lua_CFunction function)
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

    auto add = [this](const char* name, lua_CFunction function)
    {
        lua_pushlightuserdata(state_, this);
        lua_pushcclosure(state_, function, 1);
        lua_setfield(state_, -2, name);
    };

    add("key_down", keyDown);
    add("mouse_x", mouseX);
    add("mouse_y", mouseY);
    add("mouse_down", mouseDown);

    lua_setglobal(state_, "input");
}

// ------------------------------------------------------------
// Callback helpers
// ------------------------------------------------------------

void LuaRuntime::callCallback(int reference)
{
    if (!state_ || reference == LUA_NOREF)
        return;

    const int base = lua_gettop(state_);

    lua_rawgeti(state_, LUA_REGISTRYINDEX, reference);

    if (lua_pcall(state_, 0, 0, 0) != LUA_OK)
    {
        const char* error = lua_tostring(state_, -1);

        std::cerr << "Sao-1X Lua Callback Error:\n"
                  << (error ? error : "Unknown error") << '\n';
    }

    lua_settop(state_, base);
}

void LuaRuntime::callObjectCallback(
    int reference,
    ObjectInstance* instance
)
{
    if (!state_ || reference == LUA_NOREF || !instance)
        return;

    const int base = lua_gettop(state_);

    ObjectInstance* previous = currentInstance_;
    currentInstance_ = instance;

    lua_rawgeti(state_, LUA_REGISTRYINDEX, reference);

    lua_pushlightuserdata(state_, instance);

    if (lua_pcall(state_, 1, 0, 0) != LUA_OK)
    {
        const char* error = lua_tostring(state_, -1);

        std::cerr << "Sao-1X Lua Callback Error:\n"
                  << (error ? error : "Unknown error") << '\n';
    }

    lua_settop(state_, base);
    currentInstance_ = previous;
}

void LuaRuntime::invokeStart()
{
    if (started_)
        return;

    started_ = true;

    if (startCallback_ != LUA_NOREF)
        callCallback(startCallback_);
}

// ------------------------------------------------------------
// Game functions
// ------------------------------------------------------------

int LuaRuntime::setWidth(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const lua_Integer value = luaL_checkinteger(state, 1);

    if (value < 1 || value > 16384)
        return luaL_error(state, "game.width must be between 1 and 16384.");

    runtime->config_.width = static_cast<int>(value);
    runtime->engine_.setWidth(static_cast<int>(value));

    return 0;
}

int LuaRuntime::setHeight(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const lua_Integer value = luaL_checkinteger(state, 1);

    if (value < 1 || value > 16384)
        return luaL_error(state, "game.height must be between 1 and 16384.");

    runtime->config_.height = static_cast<int>(value);
    runtime->engine_.setHeight(static_cast<int>(value));

    return 0;
}

int LuaRuntime::setFramerate(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const lua_Integer value = luaL_checkinteger(state, 1);

    if (value < 1 || value > 1000)
        return luaL_error(state, "game.framerate must be between 1 and 1000.");

    runtime->config_.framerate = static_cast<int>(value);
    runtime->engine_.setFramerate(static_cast<int>(value));

    return 0;
}

int LuaRuntime::registerStart(lua_State* state)
{
    auto* runtime = getRuntime(state);
    luaL_checktype(state, 1, LUA_TFUNCTION);

    if (runtime->startCallback_ != LUA_NOREF)
        luaL_unref(state, LUA_REGISTRYINDEX, runtime->startCallback_);

    lua_pushvalue(state, 1);
    runtime->startCallback_ = luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

int LuaRuntime::registerUpdate(lua_State* state)
{
    auto* runtime = getRuntime(state);
    luaL_checktype(state, 1, LUA_TFUNCTION);

    if (runtime->updateCallback_ != LUA_NOREF)
        luaL_unref(state, LUA_REGISTRYINDEX, runtime->updateCallback_);

    lua_pushvalue(state, 1);
    runtime->updateCallback_ = luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

int LuaRuntime::waitFrames(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const lua_Integer frames = luaL_checkinteger(state, 1);

    if (frames < 1 || frames > 1000000)
        return luaL_error(
            state,
            "game.wait frames must be between 1 and 1000000."
        );

    runtime->waitFramesRemaining_ = static_cast<int>(frames);
    return 0;
}

int LuaRuntime::endGame(lua_State* state)
{
    auto* runtime = getRuntime(state);
    runtime->running_ = false;
    return 0;
}

// ------------------------------------------------------------
// Object loading and lookup
// ------------------------------------------------------------

SDL_Texture* LuaRuntime::loadImage(const std::string& path)
{
    auto existing = imageCache_.find(path);

    if (existing != imageCache_.end())
        return existing->second;

    SDL_Texture* texture = IMG_LoadTexture(
        engine_.renderer(),
        path.c_str()
    );

    if (!texture)
    {
        std::cerr << "Sao-1X: Failed to load image '"
                  << path << "': " << SDL_GetError() << '\n';
        return nullptr;
    }

    imageCache_[path] = texture;
    return texture;
}

std::vector<ObjectInstance*> LuaRuntime::getTargets(
    lua_State* state,
    int index
)
{
    std::vector<ObjectInstance*> result;

    if (lua_islightuserdata(state, index))
    {
        auto* instance = static_cast<ObjectInstance*>(
            lua_touserdata(state, index)
        );

        if (instance && !instance->destroyed)
            result.push_back(instance);

        return result;
    }

    const char* typeName = luaL_checkstring(state, index);

    for (auto& instance : objects_)
    {
        if (!instance.destroyed && instance.type == typeName)
            result.push_back(&instance);
    }

    return result;
}

ObjectInstance* LuaRuntime::getTarget(lua_State* state, int index)
{
    if (lua_islightuserdata(state, index))
    {
        auto* instance = static_cast<ObjectInstance*>(
            lua_touserdata(state, index)
        );

        return instance && !instance->destroyed ? instance : nullptr;
    }

    const char* typeName = luaL_checkstring(state, index);

    for (auto& instance : objects_)
    {
        if (!instance.destroyed && instance.type == typeName)
            return &instance;
    }

    return nullptr;
}

// ------------------------------------------------------------
// Object type creation
// ------------------------------------------------------------

int LuaRuntime::createObjectType(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* name = luaL_checkstring(state, 1);

    if (runtime->objectTypes_.count(name))
        return luaL_error(state, "Object type '%s' already exists.", name);

    ObjectType type;
    type.name = name;

    runtime->objectTypes_.emplace(name, std::move(type));

    return 0;
}

int LuaRuntime::setObjectImage(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);
    const char* imagePath = luaL_checkstring(state, 2);

    auto found = runtime->objectTypes_.find(typeName);

    if (found == runtime->objectTypes_.end())
        return luaL_error(state, "Object type '%s' does not exist.", typeName);

    SDL_Texture* texture = runtime->loadImage(imagePath);

    if (!texture)
        return luaL_error(state, "Could not load image '%s'.", imagePath);

    found->second.image = texture;

    return 0;
}

// ------------------------------------------------------------
// Object spawning and callbacks
// ------------------------------------------------------------

int LuaRuntime::spawnObject(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);
    const float x = static_cast<float>(luaL_checknumber(state, 2));
    const float y = static_cast<float>(luaL_checknumber(state, 3));

    if (!runtime->objectTypes_.count(typeName))
        return luaL_error(state, "Object type '%s' does not exist.", typeName);

    if (runtime->currentScene_.empty())
        return luaL_error(state, "Cannot spawn an object without an active scene.");

    runtime->objects_.push_back({});

    ObjectInstance* instance = &runtime->objects_.back();

    instance->type = typeName;
    instance->x = x;
    instance->y = y;

    auto callback = runtime->objectCreateCallbacks_.find(typeName);

    if (callback != runtime->objectCreateCallbacks_.end())
        runtime->callObjectCallback(callback->second, instance);

    return 0;
}

int LuaRuntime::registerObjectCreate(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);
    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(typeName))
        return luaL_error(state, "Object type '%s' does not exist.", typeName);

    auto existing = runtime->objectCreateCallbacks_.find(typeName);

    if (existing != runtime->objectCreateCallbacks_.end())
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);

    lua_pushvalue(state, 2);
    runtime->objectCreateCallbacks_[typeName] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

int LuaRuntime::registerObjectDestroy(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);
    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(typeName))
        return luaL_error(state, "Object type '%s' does not exist.", typeName);

    auto existing = runtime->objectDestroyCallbacks_.find(typeName);

    if (existing != runtime->objectDestroyCallbacks_.end())
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);

    lua_pushvalue(state, 2);
    runtime->objectDestroyCallbacks_[typeName] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

int LuaRuntime::registerObjectUpdate(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);
    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(typeName))
        return luaL_error(state, "Object type '%s' does not exist.", typeName);

    auto existing = runtime->objectUpdateCallbacks_.find(typeName);

    if (existing != runtime->objectUpdateCallbacks_.end())
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);

    lua_pushvalue(state, 2);
    runtime->objectUpdateCallbacks_[typeName] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

int LuaRuntime::registerObjectCollision(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* firstType = luaL_checkstring(state, 1);
    const char* secondType = luaL_checkstring(state, 2);

    luaL_checktype(state, 3, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(firstType))
        return luaL_error(state, "Object type '%s' does not exist.", firstType);

    if (!runtime->objectTypes_.count(secondType))
        return luaL_error(state, "Object type '%s' does not exist.", secondType);

    const std::string key =
        std::string(firstType) + "|" + secondType;

    auto existing = runtime->collisionCallbacks_.find(key);

    if (existing != runtime->collisionCallbacks_.end())
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);

    lua_pushvalue(state, 3);

    runtime->collisionCallbacks_[key] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

int LuaRuntime::registerMouseClick(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);
    const char* button = luaL_checkstring(state, 2);

    luaL_checktype(state, 3, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(typeName))
        return luaL_error(state, "Object type '%s' does not exist.", typeName);

    const std::string key =
        std::string(typeName) + "|" + normalizeKey(button);

    auto existing = runtime->mouseClickCallbacks_.find(key);

    if (existing != runtime->mouseClickCallbacks_.end())
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);

    lua_pushvalue(state, 3);

    runtime->mouseClickCallbacks_[key] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

int LuaRuntime::registerKeyHeld(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);
    const char* keyName = luaL_checkstring(state, 2);

    luaL_checktype(state, 3, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(typeName))
        return luaL_error(state, "Object type '%s' does not exist.", typeName);

    const std::string key =
        std::string(typeName) + "|" + normalizeKey(keyName);

    auto existing = runtime->keyHeldCallbacks_.find(key);

    if (existing != runtime->keyHeldCallbacks_.end())
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);

    lua_pushvalue(state, 3);

    runtime->keyHeldCallbacks_[key] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

// ------------------------------------------------------------
// Object movement
// ------------------------------------------------------------

int LuaRuntime::moveObject(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const float horizontal = static_cast<float>(
        luaL_checknumber(state, 2)
    );

    const float vertical = static_cast<float>(
        luaL_checknumber(state, 3)
    );

    auto targets = runtime->getTargets(state, 1);

    for (auto* instance : targets)
    {
        instance->velocityX = horizontal;
        instance->velocityY = vertical;
    }

    return 0;
}

int LuaRuntime::moveHorizontal(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const float speed = static_cast<float>(luaL_checknumber(state, 2));

    auto targets = runtime->getTargets(state, 1);

    for (auto* instance : targets)
        instance->velocityX = speed;

    return 0;
}

int LuaRuntime::moveVertical(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const float speed = static_cast<float>(luaL_checknumber(state, 2));

    auto targets = runtime->getTargets(state, 1);

    for (auto* instance : targets)
        instance->velocityY = speed;

    return 0;
}

int LuaRuntime::reverseHorizontal(lua_State* state)
{
    auto* runtime = getRuntime(state);

    auto targets = runtime->getTargets(state, 1);

    for (auto* instance : targets)
        instance->velocityX = -instance->velocityX;

    return 0;
}

int LuaRuntime::reverseVertical(lua_State* state)
{
    auto* runtime = getRuntime(state);

    auto targets = runtime->getTargets(state, 1);

    for (auto* instance : targets)
        instance->velocityY = -instance->velocityY;

    return 0;
}

int LuaRuntime::setObjectPosition(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const float x = static_cast<float>(luaL_checknumber(state, 2));
    const float y = static_cast<float>(luaL_checknumber(state, 3));

    auto targets = runtime->getTargets(state, 1);

    for (auto* instance : targets)
    {
        instance->x = x;
        instance->y = y;
    }

    return 0;
}

int LuaRuntime::getObjectPosition(lua_State* state)
{
    auto* runtime = getRuntime(state);

    ObjectInstance* instance = runtime->getTarget(state, 1);

    if (!instance)
        return luaL_error(state, "Object target does not exist.");

    lua_pushnumber(state, instance->x);
    lua_pushnumber(state, instance->y);

    return 2;
}

int LuaRuntime::setRandomPosition(lua_State* state)
{
    auto* runtime = getRuntime(state);

    std::uniform_real_distribution<float> xDistribution(
        0.0f,
        static_cast<float>(runtime->config_.width)
    );

    std::uniform_real_distribution<float> yDistribution(
        0.0f,
        static_cast<float>(runtime->config_.height)
    );

    auto targets = runtime->getTargets(state, 1);

    for (auto* instance : targets)
    {
        instance->x = xDistribution(randomGenerator());
        instance->y = yDistribution(randomGenerator());
    }

    return 0;
}

int LuaRuntime::setObjectSize(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const float width = static_cast<float>(
        luaL_checknumber(state, 2)
    );

    const float height = static_cast<float>(
        luaL_checknumber(state, 3)
    );

    if (width <= 0.0f || height <= 0.0f)
        return luaL_error(state, "Object dimensions must be positive.");

    auto targets = runtime->getTargets(state, 1);

    for (auto* instance : targets)
    {
        instance->width = width;
        instance->height = height;
    }

    return 0;
}

// ------------------------------------------------------------
// Object destruction
// ------------------------------------------------------------

void LuaRuntime::destroyInstance(ObjectInstance* instance)
{
    if (!instance || instance->destroyed)
        return;

    instance->destroyed = true;

    auto callback = objectDestroyCallbacks_.find(instance->type);

    if (callback != objectDestroyCallbacks_.end())
        callObjectCallback(callback->second, instance);
}

void LuaRuntime::cleanupDestroyed()
{
    for (auto iterator = objects_.begin(); iterator != objects_.end();)
    {
        if (iterator->destroyed)
            iterator = objects_.erase(iterator);
        else
            ++iterator;
    }

    previousCollisions_.clear();
}

void LuaRuntime::clearObjects()
{
    for (auto& instance : objects_)
        destroyInstance(&instance);

    cleanupDestroyed();
}

int LuaRuntime::destroyObject(lua_State* state)
{
    auto* runtime = getRuntime(state);

    if (lua_islightuserdata(state, 1))
    {
        auto* instance = static_cast<ObjectInstance*>(
            lua_touserdata(state, 1)
        );

        runtime->destroyInstance(instance);
        return 0;
    }

    const char* typeName = luaL_checkstring(state, 1);

    if (!runtime->objectTypes_.count(typeName))
        return luaL_error(state, "Object type '%s' does not exist.", typeName);

    for (auto& instance : runtime->objects_)
    {
        if (instance.type == typeName && !instance.destroyed)
            runtime->destroyInstance(&instance);
    }

    return 0;
}

// ------------------------------------------------------------
// Collision detection
// ------------------------------------------------------------

bool LuaRuntime::getBounds(
    const ObjectInstance& instance,
    SDL_FRect& bounds
) const
{
    float width = instance.width;
    float height = instance.height;

    if (width <= 0.0f || height <= 0.0f)
    {
        auto type = objectTypes_.find(instance.type);

        if (type != objectTypes_.end() && type->second.image)
        {
            float imageWidth = 0.0f;
            float imageHeight = 0.0f;

            if (SDL_GetTextureSize(
                type->second.image,
                &imageWidth,
                &imageHeight
            ))
            {
                if (width <= 0.0f)
                    width = imageWidth;

                if (height <= 0.0f)
                    height = imageHeight;
            }
        }
    }

    if (width <= 0.0f)
        width = 32.0f;

    if (height <= 0.0f)
        height = 32.0f;

    bounds = {
        instance.x,
        instance.y,
        width,
        height
    };

    return true;
}

bool LuaRuntime::objectsOverlap(
    const ObjectInstance& first,
    const ObjectInstance& second
) const
{
    SDL_FRect a{};
    SDL_FRect b{};

    getBounds(first, a);
    getBounds(second, b);

    return
        a.x < b.x + b.w &&
        a.x + a.w > b.x &&
        a.y < b.y + b.h &&
        a.y + a.h > b.y;
}

int LuaRuntime::checkCollision(lua_State* state)
{
    auto* runtime = getRuntime(state);

    ObjectInstance* first = runtime->getTarget(state, 1);
    ObjectInstance* second = runtime->getTarget(state, 2);

    if (!first || !second)
    {
        lua_pushboolean(state, false);
        return 1;
    }

    lua_pushboolean(
        state,
        runtime->objectsOverlap(*first, *second)
    );

    return 1;
}

void LuaRuntime::processCollisions()
{
    std::unordered_set<std::string> currentCollisions;

    for (auto first = objects_.begin(); first != objects_.end(); ++first)
    {
        if (first->destroyed)
            continue;

        auto second = first;
        ++second;

        for (; second != objects_.end(); ++second)
        {
            if (second->destroyed)
                continue;

            if (!objectsOverlap(*first, *second))
                continue;

            const std::string key = collisionKey(&(*first), &(*second));
            currentCollisions.insert(key);

            if (previousCollisions_.count(key))
                continue;

            const std::string forward =
                first->type + "|" + second->type;

            const std::string reverse =
                second->type + "|" + first->type;

            auto callback = collisionCallbacks_.find(forward);

            if (callback != collisionCallbacks_.end())
            {
                callObjectCallback(
                    callback->second,
                    &(*first)
                );
            }

            callback = collisionCallbacks_.find(reverse);

            if (callback != collisionCallbacks_.end())
            {
                callObjectCallback(
                    callback->second,
                    &(*second)
                );
            }
        }
    }

    previousCollisions_ = std::move(currentCollisions);
}

// ------------------------------------------------------------
// Input processing
// ------------------------------------------------------------

int LuaRuntime::keyDown(lua_State* state)
{
    const char* keyName = luaL_checkstring(state, 1);

    const SDL_Scancode code = SDL_GetScancodeFromName(keyName);

    if (code == SDL_SCANCODE_UNKNOWN)
    {
        lua_pushboolean(state, false);
        return 1;
    }

    const bool* keyboard = SDL_GetKeyboardState(nullptr);

    lua_pushboolean(state, keyboard[code]);
    return 1;
}

int LuaRuntime::mouseX(lua_State* state)
{
    float x = 0.0f;
    float y = 0.0f;

    SDL_GetMouseState(&x, &y);

    lua_pushnumber(state, x);
    return 1;
}

int LuaRuntime::mouseY(lua_State* state)
{
    float x = 0.0f;
    float y = 0.0f;

    SDL_GetMouseState(&x, &y);

    lua_pushnumber(state, y);
    return 1;
}

int LuaRuntime::mouseDown(lua_State* state)
{
    const char* button = luaL_checkstring(state, 1);

    Uint32 mask = 0;

    if (SDL_strcasecmp(button, "LEFT") == 0)
        mask = SDL_BUTTON_LMASK;
    else if (SDL_strcasecmp(button, "MIDDLE") == 0)
        mask = SDL_BUTTON_MMASK;
    else if (SDL_strcasecmp(button, "RIGHT") == 0)
        mask = SDL_BUTTON_RMASK;
    else
        return luaL_error(
            state,
            "Mouse button must be LEFT, MIDDLE, or RIGHT."
        );

    const Uint32 stateMask = SDL_GetMouseState(nullptr, nullptr);

    lua_pushboolean(state, (stateMask & mask) != 0);
    return 1;
}

void LuaRuntime::processKeyboard()
{
    const bool* keyboard = SDL_GetKeyboardState(nullptr);

    struct KeyEntry
    {
        std::string name;
        SDL_Scancode code;
    };

    static const std::vector<KeyEntry> keys = {
        {"W", SDL_SCANCODE_W},
        {"A", SDL_SCANCODE_A},
        {"S", SDL_SCANCODE_S},
        {"D", SDL_SCANCODE_D},
        {"UP", SDL_SCANCODE_UP},
        {"DOWN", SDL_SCANCODE_DOWN},
        {"LEFT", SDL_SCANCODE_LEFT},
        {"RIGHT", SDL_SCANCODE_RIGHT},
        {"SPACE", SDL_SCANCODE_SPACE},
        {"ENTER", SDL_SCANCODE_RETURN},
        {"ESCAPE", SDL_SCANCODE_ESCAPE}
    };

    for (const auto& key : keys)
    {
        if (!keyboard[key.code])
            continue;

        for (auto& instance : objects_)
        {
            if (instance.destroyed)
                continue;

            const std::string callbackKey =
                instance.type + "|" + key.name;

            auto callback = keyHeldCallbacks_.find(callbackKey);

            if (callback != keyHeldCallbacks_.end())
                callObjectCallback(callback->second, &instance);
        }
    }
}

void LuaRuntime::processMouse()
{
    float mousePositionX = 0.0f;
    float mousePositionY = 0.0f;

    const Uint32 buttons = SDL_GetMouseState(
        &mousePositionX,
        &mousePositionY
    );

    const bool left = (buttons & SDL_BUTTON_LMASK) != 0;
    const bool right = (buttons & SDL_BUTTON_RMASK) != 0;
    const bool middle = (buttons & SDL_BUTTON_MMASK) != 0;

    const bool leftPressed = left && !previousLeftMouse_;
    const bool rightPressed = right && !previousRightMouse_;
    const bool middlePressed = middle && !previousMiddleMouse_;

    previousLeftMouse_ = left;
    previousRightMouse_ = right;
    previousMiddleMouse_ = middle;

    std::string buttonName;

    if (leftPressed)
        buttonName = "LEFT";
    else if (rightPressed)
        buttonName = "RIGHT";
    else if (middlePressed)
        buttonName = "MIDDLE";
    else
        return;

    for (auto& instance : objects_)
    {
        if (instance.destroyed)
            continue;

        const std::string key =
            instance.type + "|" + buttonName;

        auto callback = mouseClickCallbacks_.find(key);

        if (callback == mouseClickCallbacks_.end())
            continue;

        SDL_FRect bounds{};
        getBounds(instance, bounds);

        const bool inside =
            mousePositionX >= bounds.x &&
            mousePositionX <= bounds.x + bounds.w &&
            mousePositionY >= bounds.y &&
            mousePositionY <= bounds.y + bounds.h;

        if (inside)
            callObjectCallback(callback->second, &instance);
    }
}

// ------------------------------------------------------------
// Scenes
// ------------------------------------------------------------

int LuaRuntime::createScene(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* name = luaL_checkstring(state, 1);

    if (runtime->scenes_.count(name))
        return luaL_error(state, "Scene '%s' already exists.", name);

    SceneData scene;
    scene.name = name;

    runtime->scenes_.emplace(name, std::move(scene));

    return 0;
}

int LuaRuntime::setSceneBackground(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* sceneName = luaL_checkstring(state, 1);
    const char* imagePath = luaL_checkstring(state, 2);

    auto found = runtime->scenes_.find(sceneName);

    if (found == runtime->scenes_.end())
        return luaL_error(state, "Scene '%s' does not exist.", sceneName);

    SDL_Texture* texture = runtime->loadImage(imagePath);

    if (!texture)
        return luaL_error(state, "Could not load scene background '%s'.", imagePath);

    found->second.background = texture;

    return 0;
}

int LuaRuntime::changeScene(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* name = luaL_checkstring(state, 1);

    auto found = runtime->scenes_.find(name);

    if (found == runtime->scenes_.end())
        return luaL_error(state, "Scene '%s' does not exist.", name);

    runtime->clearObjects();
    runtime->currentScene_ = name;

    auto callback = runtime->sceneEnterCallbacks_.find(name);

    if (callback != runtime->sceneEnterCallbacks_.end())
        runtime->callCallback(callback->second);

    return 0;
}

int LuaRuntime::registerSceneEnter(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* sceneName = luaL_checkstring(state, 1);
    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->scenes_.count(sceneName))
        return luaL_error(state, "Scene '%s' does not exist.", sceneName);

    auto existing = runtime->sceneEnterCallbacks_.find(sceneName);

    if (existing != runtime->sceneEnterCallbacks_.end())
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);

    lua_pushvalue(state, 2);

    runtime->sceneEnterCallbacks_[sceneName] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

// ------------------------------------------------------------
// Update
// ------------------------------------------------------------

void LuaRuntime::processObjectUpdates(double deltaTime)
{
    for (auto& instance : objects_)
    {
        if (instance.destroyed)
            continue;

        instance.x += instance.velocityX *
            static_cast<float>(deltaTime);

        instance.y += instance.velocityY *
            static_cast<float>(deltaTime);

        auto callback = objectUpdateCallbacks_.find(instance.type);

        if (callback != objectUpdateCallbacks_.end())
            callObjectCallback(callback->second, &instance);
    }
}

void LuaRuntime::update(double deltaTime)
{
    if (!running_)
        return;

    invokeStart();

    if (waitFramesRemaining_ > 0)
    {
        --waitFramesRemaining_;
        cleanupDestroyed();
        return;
    }

    if (updateCallback_ != LUA_NOREF)
        callCallback(updateCallback_);

    processObjectUpdates(deltaTime);
    processKeyboard();
    processMouse();
    processCollisions();

    cleanupDestroyed();
}

// ------------------------------------------------------------
// Rendering
// ------------------------------------------------------------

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
        SDL_FRect backgroundRect{
            0.0f,
            0.0f,
            static_cast<float>(width),
            static_cast<float>(height)
        };

        SDL_RenderTexture(
            renderer,
            scene->second.background,
            nullptr,
            &backgroundRect
        );
    }

    for (const auto& instance : objects_)
    {
        if (instance.destroyed)
            continue;

        auto type = objectTypes_.find(instance.type);

        if (type == objectTypes_.end() || !type->second.image)
            continue;

        float imageWidth = 0.0f;
        float imageHeight = 0.0f;

        if (!SDL_GetTextureSize(
            type->second.image,
            &imageWidth,
            &imageHeight
        ))
        {
            continue;
        }

        SDL_FRect destination{
            instance.x,
            instance.y,
            instance.width > 0.0f ? instance.width : imageWidth,
            instance.height > 0.0f ? instance.height : imageHeight
        };

        SDL_RenderTexture(
            renderer,
            type->second.image,
            nullptr,
            &destination
        );
    }
}

// ------------------------------------------------------------
// Script loading
// ------------------------------------------------------------

bool LuaRuntime::runFile(const std::string& filename)
{
    if (!state_)
    {
        std::cerr << "Sao-1X: Lua runtime is not initialized.\n";
        return false;
    }

    if (luaL_dofile(state_, filename.c_str()) != LUA_OK)
    {
        const char* error = lua_tostring(state_, -1);

        std::cerr << "\nSao-1X Lua Error:\n"
                  << (error ? error : "Unknown error") << '\n';

        lua_pop(state_, 1);
        return false;
    }

    std::cout << "Sao-1X: Loaded " << filename << '\n';
    return true;
}
