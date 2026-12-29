#include "lua_runtime.hpp"

#include <iostream>
#include <utility>

LuaRuntime::LuaRuntime(GameConfig& config, Engine& engine)
    : config_(config),
      engine_(engine)
{
}

LuaRuntime::~LuaRuntime()
{
    for (auto& entry : imageCache_)
    {
        if (entry.second)
        {
            SDL_DestroyTexture(entry.second);
        }
    }

    imageCache_.clear();

    if (state_)
    {
        for (const auto& entry : objectCreateCallbacks_)
            luaL_unref(state_, LUA_REGISTRYINDEX, entry.second);

        for (const auto& entry : objectDestroyCallbacks_)
            luaL_unref(state_, LUA_REGISTRYINDEX, entry.second);

        for (const auto& entry : sceneEnterCallbacks_)
            luaL_unref(state_, LUA_REGISTRYINDEX, entry.second);

        lua_close(state_);
        state_ = nullptr;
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

    std::cout << "Sao-1X: Lua runtime initialized.\n";

    return true;
}

void LuaRuntime::registerGameFunctions()
{
    lua_newtable(state_);

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, setWidth, 1);
    lua_setfield(state_, -2, "width");

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, setHeight, 1);
    lua_setfield(state_, -2, "height");

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, setFramerate, 1);
    lua_setfield(state_, -2, "framerate");

    lua_setglobal(state_, "game");
}

void LuaRuntime::registerObjectFunctions()
{
    lua_newtable(state_);

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, createObjectType, 1);
    lua_setfield(state_, -2, "create_type");

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, setObjectImage, 1);
    lua_setfield(state_, -2, "set_image");

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, spawnObject, 1);
    lua_setfield(state_, -2, "spawn");

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, registerObjectCreate, 1);
    lua_setfield(state_, -2, "on_create");

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, registerObjectDestroy, 1);
    lua_setfield(state_, -2, "on_destroy");

    lua_setglobal(state_, "object");
}

void LuaRuntime::registerSceneFunctions()
{
    lua_newtable(state_);

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, createScene, 1);
    lua_setfield(state_, -2, "create");

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, setSceneBackground, 1);
    lua_setfield(state_, -2, "set_background");

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, changeScene, 1);
    lua_setfield(state_, -2, "change");

    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, registerSceneEnter, 1);
    lua_setfield(state_, -2, "on_enter");

    lua_setglobal(state_, "scene");
}

int LuaRuntime::setWidth(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    lua_Integer value = luaL_checkinteger(state, 1);

    if (value < 1 || value > 16384)
    {
        return luaL_error(
            state,
            "game.width must be between 1 and 16384."
        );
    }

    runtime->config_.width = static_cast<int>(value);
    runtime->engine_.setWidth(static_cast<int>(value));

    return 0;
}

int LuaRuntime::setHeight(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    lua_Integer value = luaL_checkinteger(state, 1);

    if (value < 1 || value > 16384)
    {
        return luaL_error(
            state,
            "game.height must be between 1 and 16384."
        );
    }

    runtime->config_.height = static_cast<int>(value);
    runtime->engine_.setHeight(static_cast<int>(value));

    return 0;
}

int LuaRuntime::setFramerate(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    lua_Integer value = luaL_checkinteger(state, 1);

    if (value < 1 || value > 1000)
    {
        return luaL_error(
            state,
            "game.framerate must be between 1 and 1000."
        );
    }

    runtime->config_.framerate = static_cast<int>(value);
    runtime->engine_.setFramerate(static_cast<int>(value));

    return 0;
}

SDL_Texture* LuaRuntime::loadImage(const std::string& path)
{
    auto existing = imageCache_.find(path);

    if (existing != imageCache_.end())
    {
        return existing->second;
    }

    SDL_Texture* texture = IMG_LoadTexture(
        engine_.renderer(),
        path.c_str()
    );

    if (!texture)
    {
        std::cerr << "Sao-1X: Failed to load image '"
                  << path << "': "
                  << SDL_GetError() << '\n';

        return nullptr;
    }

    imageCache_[path] = texture;

    return texture;
}

int LuaRuntime::createObjectType(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    const char* name = luaL_checkstring(state, 1);

    if (runtime->objectTypes_.count(name))
    {
        return luaL_error(
            state,
            "Object type '%s' already exists.",
            name
        );
    }

    ObjectType type;
    type.name = name;

    runtime->objectTypes_.emplace(name, std::move(type));

    return 0;
}

int LuaRuntime::setObjectImage(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);
    const char* imagePath = luaL_checkstring(state, 2);

    auto found = runtime->objectTypes_.find(typeName);

    if (found == runtime->objectTypes_.end())
    {
        return luaL_error(
            state,
            "Object type '%s' does not exist.",
            typeName
        );
    }

    SDL_Texture* texture = runtime->loadImage(imagePath);

    if (!texture)
    {
        return luaL_error(
            state,
            "Could not load image '%s'.",
            imagePath
        );
    }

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
        const char* error = lua_tostring(state_, -1);

        std::cerr << "Sao-1X Lua Callback Error:\n"
                  << (error ? error : "Unknown error")
                  << '\n';

        lua_pop(state_, 1);
    }
}

int LuaRuntime::spawnObject(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);

    const float x = static_cast<float>(
        luaL_checknumber(state, 2)
    );

    const float y = static_cast<float>(
        luaL_checknumber(state, 3)
    );

    auto found = runtime->objectTypes_.find(typeName);

    if (found == runtime->objectTypes_.end())
    {
        return luaL_error(
            state,
            "Object type '%s' does not exist.",
            typeName
        );
    }

    if (runtime->currentScene_.empty())
    {
        return luaL_error(
            state,
            "Cannot spawn an object without an active scene."
        );
    }

    runtime->objects_.push_back({
        typeName,
        x,
        y
    });

    auto callback = runtime->objectCreateCallbacks_.find(typeName);

    if (callback != runtime->objectCreateCallbacks_.end())
    {
        runtime->callCallback(callback->second);
    }

    return 0;
}

int LuaRuntime::registerObjectCreate(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);

    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(typeName))
    {
        return luaL_error(
            state,
            "Object type '%s' does not exist.",
            typeName
        );
    }

    auto existing = runtime->objectCreateCallbacks_.find(typeName);

    if (existing != runtime->objectCreateCallbacks_.end())
    {
        luaL_unref(
            state,
            LUA_REGISTRYINDEX,
            existing->second
        );
    }

    lua_pushvalue(state, 2);

    runtime->objectCreateCallbacks_[typeName] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

int LuaRuntime::registerObjectDestroy(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);

    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(typeName))
    {
        return luaL_error(
            state,
            "Object type '%s' does not exist.",
            typeName
        );
    }

    auto existing = runtime->objectDestroyCallbacks_.find(typeName);

    if (existing != runtime->objectDestroyCallbacks_.end())
    {
        luaL_unref(
            state,
            LUA_REGISTRYINDEX,
            existing->second
        );
    }

    lua_pushvalue(state, 2);

    runtime->objectDestroyCallbacks_[typeName] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

int LuaRuntime::createScene(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    const char* name = luaL_checkstring(state, 1);

    if (runtime->scenes_.count(name))
    {
        return luaL_error(
            state,
            "Scene '%s' already exists.",
            name
        );
    }

    SceneData scene;
    scene.name = name;

    runtime->scenes_.emplace(name, std::move(scene));

    return 0;
}

int LuaRuntime::setSceneBackground(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    const char* sceneName = luaL_checkstring(state, 1);
    const char* imagePath = luaL_checkstring(state, 2);

    auto found = runtime->scenes_.find(sceneName);

    if (found == runtime->scenes_.end())
    {
        return luaL_error(
            state,
            "Scene '%s' does not exist.",
            sceneName
        );
    }

    SDL_Texture* texture = runtime->loadImage(imagePath);

    if (!texture)
    {
        return luaL_error(
            state,
            "Could not load scene background '%s'.",
            imagePath
        );
    }

    found->second.background = texture;

    return 0;
}

int LuaRuntime::changeScene(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    const char* name = luaL_checkstring(state, 1);

    auto found = runtime->scenes_.find(name);

    if (found == runtime->scenes_.end())
    {
        return luaL_error(
            state,
            "Scene '%s' does not exist.",
            name
        );
    }

    std::vector<ObjectInstance> previousObjects =
        std::move(runtime->objects_);

    runtime->objects_.clear();
    runtime->currentScene_ = name;

    for (const auto& instance : previousObjects)
    {
        auto callback =
            runtime->objectDestroyCallbacks_.find(instance.type);

        if (callback != runtime->objectDestroyCallbacks_.end())
        {
            runtime->callCallback(callback->second);
        }
    }

    auto callback = runtime->sceneEnterCallbacks_.find(name);

    if (callback != runtime->sceneEnterCallbacks_.end())
    {
        runtime->callCallback(callback->second);
    }

    return 0;
}

int LuaRuntime::registerSceneEnter(lua_State* state)
{
    LuaRuntime* runtime = getRuntime(state);

    const char* sceneName = luaL_checkstring(state, 1);

    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->scenes_.count(sceneName))
    {
        return luaL_error(
            state,
            "Scene '%s' does not exist.",
            sceneName
        );
    }

    auto existing = runtime->sceneEnterCallbacks_.find(sceneName);

    if (existing != runtime->sceneEnterCallbacks_.end())
    {
        luaL_unref(
            state,
            LUA_REGISTRYINDEX,
            existing->second
        );
    }

    lua_pushvalue(state, 2);

    runtime->sceneEnterCallbacks_[sceneName] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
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
            imageWidth,
            imageHeight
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
    {
        std::cerr << "Sao-1X: Lua runtime is not initialized.\n";
        return false;
    }

    if (luaL_dofile(state_, filename.c_str()) != LUA_OK)
    {
        const char* error = lua_tostring(state_, -1);

        std::cerr << "\nSao-1X Lua Error:\n"
                  << (error ? error : "Unknown error")
                  << '\n';

        lua_pop(state_, 1);

        return false;
    }

    std::cout << "Sao-1X: Loaded " << filename << '\n';

    return true;
}
