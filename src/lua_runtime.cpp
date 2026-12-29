#include "lua_runtime.hpp"

#include <algorithm>
#include <iostream>
#include <utility>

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
                luaL_unref(state_, LUA_REGISTRYINDEX, entry.second);
        };

        unrefMap(objectCreateCallbacks_);
        unrefMap(objectDestroyCallbacks_);
        unrefMap(sceneEnterCallbacks_);
        unrefMap(collisionCallbacks_);

        for (const auto& wait : frameWaits_)
        {
            if (wait.callbackReference != LUA_NOREF)
                luaL_unref(state_, LUA_REGISTRYINDEX, wait.callbackReference);
        }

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
// Lua API registration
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
    add("on_update", registerUpdate);
    add("wait", waitFrames);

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

    add("move", moveObject);
    add("set_position", setObjectPosition);
    add("get_position", getObjectPosition);
    add("destroy", destroyObject);
    add("set_size", setObjectSize);
    add("on_collision", registerCollision);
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

void LuaRuntime::callCallback(
    int reference,
    lua_Integer value
)
{
    if (!state_ || reference == LUA_NOREF)
        return;

    const int base = lua_gettop(state_);

    lua_rawgeti(state_, LUA_REGISTRYINDEX, reference);
    lua_pushinteger(state_, value);

    if (lua_pcall(state_, 1, 0, 0) != LUA_OK)
    {
        const char* error = lua_tostring(state_, -1);

        std::cerr << "Sao-1X Lua Callback Error:\n"
                  << (error ? error : "Unknown error") << '\n';
    }

    lua_settop(state_, base);
}

void LuaRuntime::callCallback(
    int reference,
    lua_Integer id,
    lua_Number x,
    lua_Number y
)
{
    if (!state_ || reference == LUA_NOREF)
        return;

    const int base = lua_gettop(state_);

    lua_rawgeti(state_, LUA_REGISTRYINDEX, reference);
    lua_pushinteger(state_, id);
    lua_pushnumber(state_, x);
    lua_pushnumber(state_, y);

    if (lua_pcall(state_, 3, 0, 0) != LUA_OK)
    {
        const char* error = lua_tostring(state_, -1);

        std::cerr << "Sao-1X Lua Callback Error:\n"
                  << (error ? error : "Unknown error") << '\n';
    }

    lua_settop(state_, base);
}

void LuaRuntime::callCallback(
    int reference,
    lua_Number value
)
{
    if (!state_ || reference == LUA_NOREF)
        return;

    const int base = lua_gettop(state_);

    lua_rawgeti(state_, LUA_REGISTRYINDEX, reference);
    lua_pushnumber(state_, value);

    if (lua_pcall(state_, 1, 0, 0) != LUA_OK)
    {
        const char* error = lua_tostring(state_, -1);

        std::cerr << "Sao-1X Lua Callback Error:\n"
                  << (error ? error : "Unknown error") << '\n';
    }

    lua_settop(state_, base);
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

int LuaRuntime::registerUpdate(lua_State* state)
{
    auto* runtime = getRuntime(state);
    luaL_checktype(state, 1, LUA_TFUNCTION);

    if (runtime->updateCallback_ != LUA_NOREF)
    {
        luaL_unref(
            state,
            LUA_REGISTRYINDEX,
            runtime->updateCallback_
        );
    }

    lua_pushvalue(state, 1);
    runtime->updateCallback_ = luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

int LuaRuntime::waitFrames(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const lua_Integer frames = luaL_checkinteger(state, 1);
    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (frames < 1 || frames > 1000000)
        return luaL_error(state, "game.wait frames must be between 1 and 1000000.");

    lua_pushvalue(state, 2);

    const int reference = luaL_ref(state, LUA_REGISTRYINDEX);

    runtime->frameWaits_.push_back({
        static_cast<int>(frames),
        reference
    });

    return 0;
}

// ------------------------------------------------------------
// Object image loading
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

// ------------------------------------------------------------
// Object lookup and collision bounds
// ------------------------------------------------------------

ObjectInstance* LuaRuntime::findObject(std::uint64_t id)
{
    auto found = std::find_if(
        objects_.begin(),
        objects_.end(),
        [id](const ObjectInstance& object)
        {
            return object.id == id;
        }
    );

    return found == objects_.end() ? nullptr : &(*found);
}

const ObjectInstance* LuaRuntime::findObject(
    std::uint64_t id
) const
{
    auto found = std::find_if(
        objects_.begin(),
        objects_.end(),
        [id](const ObjectInstance& object)
        {
            return object.id == id;
        }
    );

    return found == objects_.end() ? nullptr : &(*found);
}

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

    // Default collision dimensions for objects without images.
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

// ------------------------------------------------------------
// Object type creation and images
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
// Object lifecycle
// ------------------------------------------------------------

int LuaRuntime::spawnObject(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* typeName = luaL_checkstring(state, 1);
    const float x = static_cast<float>(luaL_checknumber(state, 2));
    const float y = static_cast<float>(luaL_checknumber(state, 3));

    auto type = runtime->objectTypes_.find(typeName);

    if (type == runtime->objectTypes_.end())
        return luaL_error(state, "Object type '%s' does not exist.", typeName);

    if (runtime->currentScene_.empty())
        return luaL_error(state, "Cannot spawn an object without an active scene.");

    ObjectInstance instance;
    instance.id = runtime->nextObjectId_++;
    instance.type = typeName;
    instance.x = x;
    instance.y = y;

    runtime->objects_.push_back(instance);

    const std::uint64_t id = instance.id;

    auto callback = runtime->objectCreateCallbacks_.find(typeName);

    if (callback != runtime->objectCreateCallbacks_.end())
    {
        runtime->callCallback(
            callback->second,
            static_cast<lua_Integer>(id),
            x,
            y
        );
    }

    lua_pushinteger(state, static_cast<lua_Integer>(id));
    return 1;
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
    {
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);
    }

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
    {
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);
    }

    lua_pushvalue(state, 2);
    runtime->objectDestroyCallbacks_[typeName] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

void LuaRuntime::destroyObjectInternal(std::uint64_t id)
{
    auto found = std::find_if(
        objects_.begin(),
        objects_.end(),
        [id](const ObjectInstance& object)
        {
            return object.id == id;
        }
    );

    if (found == objects_.end())
        return;

    const std::string typeName = found->type;

    objects_.erase(found);

    auto collision = collisionCallbacks_.find(id);

    if (collision != collisionCallbacks_.end())
    {
        luaL_unref(
            state_,
            LUA_REGISTRYINDEX,
            collision->second
        );

        collisionCallbacks_.erase(collision);
    }

    auto callback = objectDestroyCallbacks_.find(typeName);

    if (callback != objectDestroyCallbacks_.end())
    {
        callCallback(
            callback->second,
            static_cast<lua_Integer>(id)
        );
    }
}

void LuaRuntime::clearObjects()
{
    std::vector<std::uint64_t> ids;

    for (const auto& object : objects_)
        ids.push_back(object.id);

    for (const auto id : ids)
        destroyObjectInternal(id);
}

int LuaRuntime::destroyObject(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const lua_Integer rawId = luaL_checkinteger(state, 1);

    if (rawId <= 0)
        return luaL_error(state, "Invalid object ID.");

    if (!runtime->findObject(static_cast<std::uint64_t>(rawId)))
        return luaL_error(state, "Object ID does not exist.");

    runtime->destroyObjectInternal(
        static_cast<std::uint64_t>(rawId)
    );

    return 0;
}

// ------------------------------------------------------------
// Positioning and movement
// ------------------------------------------------------------

int LuaRuntime::moveObject(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const lua_Integer rawId = luaL_checkinteger(state, 1);
    const float dx = static_cast<float>(luaL_checknumber(state, 2));
    const float dy = static_cast<float>(luaL_checknumber(state, 3));

    if (rawId <= 0)
        return luaL_error(state, "Invalid object ID.");

    auto* object = runtime->findObject(
        static_cast<std::uint64_t>(rawId)
    );

    if (!object)
        return luaL_error(state, "Object ID does not exist.");

    object->x += dx;
    object->y += dy;

    return 0;
}

int LuaRuntime::setObjectPosition(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const lua_Integer rawId = luaL_checkinteger(state, 1);
    const float x = static_cast<float>(luaL_checknumber(state, 2));
    const float y = static_cast<float>(luaL_checknumber(state, 3));

    if (rawId <= 0)
        return luaL_error(state, "Invalid object ID.");

    auto* object = runtime->findObject(
        static_cast<std::uint64_t>(rawId)
    );

    if (!object)
        return luaL_error(state, "Object ID does not exist.");

    object->x = x;
    object->y = y;

    return 0;
}

int LuaRuntime::getObjectPosition(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const lua_Integer rawId = luaL_checkinteger(state, 1);

    if (rawId <= 0)
        return luaL_error(state, "Invalid object ID.");

    auto* object = runtime->findObject(
        static_cast<std::uint64_t>(rawId)
    );

    if (!object)
        return luaL_error(state, "Object ID does not exist.");

    lua_pushnumber(state, object->x);
    lua_pushnumber(state, object->y);

    return 2;
}

int LuaRuntime::setObjectSize(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const lua_Integer rawId = luaL_checkinteger(state, 1);
    const float width = static_cast<float>(luaL_checknumber(state, 2));
    const float height = static_cast<float>(luaL_checknumber(state, 3));

    if (rawId <= 0)
        return luaL_error(state, "Invalid object ID.");

    if (width <= 0.0f || height <= 0.0f)
        return luaL_error(state, "Object dimensions must be positive.");

    auto* object = runtime->findObject(
        static_cast<std::uint64_t>(rawId)
    );

    if (!object)
        return luaL_error(state, "Object ID does not exist.");

    object->width = width;
    object->height = height;

    return 0;
}

// ------------------------------------------------------------
// Collision detection
// ------------------------------------------------------------

int LuaRuntime::registerCollision(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const lua_Integer rawId = luaL_checkinteger(state, 1);
    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (rawId <= 0)
        return luaL_error(state, "Invalid object ID.");

    if (!runtime->findObject(static_cast<std::uint64_t>(rawId)))
        return luaL_error(state, "Object ID does not exist.");

    const auto id = static_cast<std::uint64_t>(rawId);

    auto existing = runtime->collisionCallbacks_.find(id);

    if (existing != runtime->collisionCallbacks_.end())
    {
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);
    }

    lua_pushvalue(state, 2);
    runtime->collisionCallbacks_[id] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

int LuaRuntime::checkCollision(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const lua_Integer firstId = luaL_checkinteger(state, 1);
    const lua_Integer secondId = luaL_checkinteger(state, 2);

    if (firstId <= 0 || secondId <= 0)
        return luaL_error(state, "Invalid object ID.");

    const auto* first = runtime->findObject(
        static_cast<std::uint64_t>(firstId)
    );

    const auto* second = runtime->findObject(
        static_cast<std::uint64_t>(secondId)
    );

    if (!first || !second)
        return luaL_error(state, "Object ID does not exist.");

    lua_pushboolean(
        state,
        runtime->objectsOverlap(*first, *second)
    );

    return 1;
}

void LuaRuntime::processCollisions()
{
    std::vector<std::pair<std::uint64_t, std::uint64_t>> collisions;

    for (std::size_t i = 0; i < objects_.size(); ++i)
    {
        for (std::size_t j = i + 1; j < objects_.size(); ++j)
        {
            if (objectsOverlap(objects_[i], objects_[j]))
            {
                collisions.emplace_back(
                    objects_[i].id,
                    objects_[j].id
                );
            }
        }
    }

    for (const auto& pair : collisions)
    {
        const auto firstId = pair.first;
        const auto secondId = pair.second;

        if (findObject(firstId))
        {
            auto callback = collisionCallbacks_.find(firstId);

            if (callback != collisionCallbacks_.end())
            {
                const int reference = callback->second;

                callCallback(
                    reference,
                    static_cast<lua_Integer>(secondId)
                );
            }
        }

        if (findObject(secondId))
        {
            auto callback = collisionCallbacks_.find(secondId);

            if (callback != collisionCallbacks_.end())
            {
                const int reference = callback->second;

                callCallback(
                    reference,
                    static_cast<lua_Integer>(firstId)
                );
            }
        }
    }
}

// ------------------------------------------------------------
// Keyboard and mouse input
// ------------------------------------------------------------

int LuaRuntime::keyDown(lua_State* state)
{
    luaL_checkstring(state, 1);

    const char* keyName = lua_tostring(state, 1);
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
    {
        luaL_unref(state, LUA_REGISTRYINDEX, existing->second);
    }

    lua_pushvalue(state, 2);
    runtime->sceneEnterCallbacks_[sceneName] =
        luaL_ref(state, LUA_REGISTRYINDEX);

    return 0;
}

// ------------------------------------------------------------
// Per-frame update and frame waits
// ------------------------------------------------------------

void LuaRuntime::update(double deltaTime)
{
    if (updateCallback_ != LUA_NOREF)
    {
        const int reference = updateCallback_;
        callCallback(reference, static_cast<lua_Number>(deltaTime));
    }

    std::vector<int> readyCallbacks;

    for (auto& wait : frameWaits_)
    {
        --wait.framesRemaining;

        if (wait.framesRemaining <= 0)
        {
            readyCallbacks.push_back(wait.callbackReference);
            wait.callbackReference = LUA_NOREF;
        }
    }

    frameWaits_.erase(
        std::remove_if(
            frameWaits_.begin(),
            frameWaits_.end(),
            [](const FrameWait& wait)
            {
                return wait.framesRemaining <= 0;
            }
        ),
        frameWaits_.end()
    );

    for (const int reference : readyCallbacks)
    {
        callCallback(reference);

        luaL_unref(
            state_,
            LUA_REGISTRYINDEX,
            reference
        );
    }

    processCollisions();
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

// ------------------------------------------------------------
// Lua script loading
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
