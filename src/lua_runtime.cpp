#include "lua_runtime.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <cctype>
#include <iostream>
#include <iterator>
#include <utility>
#include <vector>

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

        if (gameStartCallback_ != LUA_NOREF)
            luaL_unref(state_, LUA_REGISTRYINDEX, gameStartCallback_);

        for (auto& task : tasks_)
        {
            if (task.threadReference != LUA_NOREF)
                luaL_unref(
                    state_,
                    LUA_REGISTRYINDEX,
                    task.threadReference
                );
        }

        lua_close(state_);
        state_ = nullptr;
    }

    for (auto& entry : audioCache_)
    {
        if (entry.second)
            MIX_DestroyAudio(entry.second);
    }
    audioCache_.clear();

    if (audioMixer_)
    {
        MIX_DestroyMixer(audioMixer_);
        audioMixer_ = nullptr;
    }

    if (audioInitialized_)
    {
        MIX_Quit();
        audioInitialized_ = false;
    }

    for (auto& entry : imageCache_)
    {
        for (SDL_Texture* texture : entry.second.frames)
        {
            if (texture)
                SDL_DestroyTexture(texture);
        }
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
    registerScoreFunctions();
    registerAudioFunctions();
    registerMessageFunctions();

    if (MIX_Init())
    {
        audioInitialized_ = true;
        audioMixer_ = MIX_CreateMixerDevice(
            SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
            nullptr
        );

        if (!audioMixer_)
        {
            std::cerr
                << "Sao-1X: Audio is unavailable: "
                << SDL_GetError() << '\n';
        }
    }
    else
    {
        std::cerr
            << "Sao-1X: SDL3_mixer initialization failed: "
            << SDL_GetError() << '\n';
    }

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
    add("on_start", registerGameStart);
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

void LuaRuntime::registerScoreFunctions()
{
    lua_newtable(state_);

    auto add = [&](const char* name, lua_CFunction function)
    {
        lua_pushlightuserdata(state_, this);
        lua_pushcclosure(state_, function, 1);
        lua_setfield(state_, -2, name);
    };

    add("set", setScore);
    add("add", addScore);
    lua_setglobal(state_, "score");

    lua_newtable(state_);
    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, showHighScores, 1);
    lua_setfield(state_, -2, "show");
    lua_setglobal(state_, "highscore");
}

void LuaRuntime::registerAudioFunctions()
{
    lua_newtable(state_);
    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, playAudio, 1);
    lua_setfield(state_, -2, "play");
    lua_setglobal(state_, "audio");
}

void LuaRuntime::registerMessageFunctions()
{
    lua_newtable(state_);
    lua_pushlightuserdata(state_, this);
    lua_pushcclosure(state_, showMessage, 1);
    lua_setfield(state_, -2, "show");
    lua_setglobal(state_, "message");
}

int LuaRuntime::setWidth(lua_State* state)
{
    auto* runtime = getRuntime(state);

    int value = static_cast<int>(
        luaL_checkinteger(state, 1)
    );

    if (value < 1 || value > 16384)
        return luaL_error(state, "Invalid game width.");

    runtime->config_.width = value;
    runtime->engine_.setWidth(value);

    return 0;
}

int LuaRuntime::setHeight(lua_State* state)
{
    auto* runtime = getRuntime(state);

    int value = static_cast<int>(
        luaL_checkinteger(state, 1)
    );

    if (value < 1 || value > 16384)
        return luaL_error(state, "Invalid game height.");

    runtime->config_.height = value;
    runtime->engine_.setHeight(value);

    return 0;
}

int LuaRuntime::setFramerate(lua_State* state)
{
    auto* runtime = getRuntime(state);

    int value = static_cast<int>(
        luaL_checkinteger(state, 1)
    );

    if (value < 1 || value > 1000)
        return luaL_error(state, "Invalid game framerate.");

    runtime->config_.framerate = value;
    runtime->engine_.setFramerate(value);

    return 0;
}

int LuaRuntime::registerGameStart(lua_State* state)
{
    auto* runtime = getRuntime(state);

    luaL_checktype(state, 1, LUA_TFUNCTION);

    if (runtime->gameStartCallback_ != LUA_NOREF)
    {
        luaL_unref(
            state,
            LUA_REGISTRYINDEX,
            runtime->gameStartCallback_
        );
    }

    lua_pushvalue(state, 1);

    runtime->gameStartCallback_ = luaL_ref(
        state,
        LUA_REGISTRYINDEX
    );

    return 0;
}

int LuaRuntime::setScore(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const lua_Number value = luaL_checknumber(state, 1);

    if (!std::isfinite(static_cast<double>(value)))
        return luaL_error(state, "Score must be a finite number.");

    runtime->currentScore_ = static_cast<double>(value);
    return 0;
}

int LuaRuntime::addScore(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const lua_Number value = luaL_checknumber(state, 1);

    if (!std::isfinite(static_cast<double>(value)))
        return luaL_error(state, "Score amount must be a finite number.");

    runtime->currentScore_ += static_cast<double>(value);
    return 0;
}

int LuaRuntime::showHighScores(lua_State* state)
{
    auto* runtime = getRuntime(state);
    runtime->loadHighScores();

    if (runtime->currentScore_ > 0.0)
    {
        runtime->highScores_.push_back(runtime->currentScore_);
        std::sort(
            runtime->highScores_.begin(),
            runtime->highScores_.end(),
            std::greater<double>()
        );

        if (runtime->highScores_.size() > 10)
            runtime->highScores_.resize(10);

        runtime->saveHighScores();
    }

    runtime->messageText_.clear();
    runtime->highScoresVisible_ = true;
    runtime->highScoresExpiresAt_ = SDL_GetTicks() + 8000;
    return 0;
}

int LuaRuntime::playAudio(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* path = luaL_checkstring(state, 1);

    if (!runtime->audioMixer_)
        return luaL_error(state, "Audio playback is unavailable.");

    std::string extension = std::filesystem::path(path).extension().string();
    std::transform(
        extension.begin(),
        extension.end(),
        extension.begin(),
        [](unsigned char character)
        {
            return static_cast<char>(std::tolower(character));
        }
    );

    if (extension != ".wav" && extension != ".mp3" && extension != ".ogg")
    {
        return luaL_error(
            state,
            "Unsupported audio format. Sao-1X supports WAV, MP3, and OGG."
        );
    }

    MIX_Audio* audio = nullptr;
    auto cached = runtime->audioCache_.find(path);

    if (cached != runtime->audioCache_.end())
    {
        audio = cached->second;
    }
    else
    {
        audio = MIX_LoadAudio(runtime->audioMixer_, path, false);
        if (!audio)
        {
            const std::string error = SDL_GetError();
            return luaL_error(
                state,
                "Could not load audio '%s': %s",
                path,
                error.c_str()
            );
        }

        runtime->audioCache_.emplace(path, audio);
    }

    if (!MIX_PlayAudio(runtime->audioMixer_, audio))
    {
        const std::string error = SDL_GetError();
        return luaL_error(
            state,
            "Could not play audio '%s': %s",
            path,
            error.c_str()
        );
    }

    return 0;
}

int LuaRuntime::showMessage(lua_State* state)
{
    auto* runtime = getRuntime(state);
    const char* message = luaL_checkstring(state, 1);

    runtime->messageText_ = message;
    runtime->highScoresVisible_ = false;
    runtime->messageExpiresAt_ = SDL_GetTicks() + 3500;
    return 0;
}

void LuaRuntime::loadHighScores()
{
    if (highScoresLoaded_)
        return;

    highScoresLoaded_ = true;
    std::ifstream input(".sao1x_highscores.dat");
    double value = 0.0;

    while (input >> value)
    {
        if (std::isfinite(value))
            highScores_.push_back(value);
    }

    std::sort(
        highScores_.begin(),
        highScores_.end(),
        std::greater<double>()
    );

    if (highScores_.size() > 10)
        highScores_.resize(10);
}

void LuaRuntime::saveHighScores() const
{
    std::ofstream output(".sao1x_highscores.dat", std::ios::trunc);
    if (!output)
    {
        std::cerr << "Sao-1X: Could not save the local high-score table.\n";
        return;
    }

    output << std::setprecision(17);
    for (double value : highScores_)
        output << value << '\n';
}

ImageAsset* LuaRuntime::loadImage(const std::string& path)
{
    auto cached = imageCache_.find(path);
    if (cached != imageCache_.end())
        return &cached->second;

    ImageAsset asset;
    std::string extension = std::filesystem::path(path).extension().string();
    std::transform(
        extension.begin(),
        extension.end(),
        extension.begin(),
        [](unsigned char character)
        {
            return static_cast<char>(std::tolower(character));
        }
    );

    if (extension == ".gif")
    {
        IMG_Animation* animation = IMG_LoadAnimation(path.c_str());
        if (!animation)
        {
            std::cerr
                << "Sao-1X: Failed to load GIF " << path << ": "
                << SDL_GetError() << '\n';
            return nullptr;
        }

        for (int frame = 0; frame < animation->count; ++frame)
        {
            SDL_Texture* texture = SDL_CreateTextureFromSurface(
                engine_.renderer(),
                animation->frames[frame]
            );

            if (!texture)
            {
                std::cerr
                    << "Sao-1X: Failed to create GIF frame texture for "
                    << path << ": " << SDL_GetError() << '\n';

                for (SDL_Texture* loaded : asset.frames)
                    SDL_DestroyTexture(loaded);

                IMG_FreeAnimation(animation);
                return nullptr;
            }

            asset.frames.push_back(texture);
            const int delay = animation->delays
                ? animation->delays[frame]
                : 100;
            asset.frameDelays.push_back(std::max(10, delay));
        }

        IMG_FreeAnimation(animation);
    }
    else
    {
        SDL_Texture* texture = IMG_LoadTexture(
            engine_.renderer(),
            path.c_str()
        );

        if (!texture)
        {
            std::cerr
                << "Sao-1X: Failed to load image " << path << ": "
                << SDL_GetError() << '\n';
            return nullptr;
        }

        asset.frames.push_back(texture);
        asset.frameDelays.push_back(0);
    }

    if (asset.frames.empty())
        return nullptr;

    asset.lastFrameTime = SDL_GetTicks();
    auto inserted = imageCache_.emplace(path, std::move(asset));
    return &inserted.first->second;
}

void LuaRuntime::updateImageAssets(Uint64 currentTime)
{
    for (auto& entry : imageCache_)
    {
        ImageAsset& asset = entry.second;
        if (asset.frames.size() < 2)
            continue;

        while (asset.currentFrame < asset.frameDelays.size())
        {
            const Uint64 delay = static_cast<Uint64>(
                std::max(10, asset.frameDelays[asset.currentFrame])
            );

            if (currentTime - asset.lastFrameTime < delay)
                break;

            asset.lastFrameTime += delay;
            asset.currentFrame =
                (asset.currentFrame + 1) % asset.frames.size();
        }
    }
}

void LuaRuntime::setObjectGlobals(
    lua_State* thread,
    ObjectInstance* owner,
    ObjectInstance* other
)
{
    auto setReference = [&](const char* globalName, ObjectInstance* instance)
    {
        if (!instance)
        {
            lua_pushnil(thread);
            lua_setglobal(thread, globalName);
            return;
        }

        lua_newtable(thread);

        lua_pushlightuserdata(thread, instance);
        lua_setfield(thread, -2, "_instance");

        lua_pushstring(thread, instance->type.c_str());
        lua_setfield(thread, -2, "type");

        lua_pushnumber(thread, instance->x);
        lua_setfield(thread, -2, "x");

        lua_pushnumber(thread, instance->y);
        lua_setfield(thread, -2, "y");

        lua_setglobal(thread, globalName);
    };

    setReference("self", owner);
    setReference("other", other);
}

int LuaRuntime::createObjectType(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* name = luaL_checkstring(state, 1);

    if (runtime->objectTypes_.count(name))
        return luaL_error(state, "Object type already exists.");

    ObjectType type;
    type.name = name;

    runtime->objectTypes_.emplace(
        name,
        std::move(type)
    );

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

    ImageAsset* image = runtime->loadImage(path);

    if (!image)
        return luaL_error(state, "Could not load object image.");

    found->second.image = image;

    return 0;
}

ObjectInstance* LuaRuntime::resolveObject(
    lua_State* state,
    int index
)
{
    if (!lua_istable(state, index))
        return nullptr;

    lua_getfield(state, index, "_instance");

    auto* instance = static_cast<ObjectInstance*>(
        lua_touserdata(state, -1)
    );

    lua_pop(state, 1);

    return instance;
}

ObjectInstance* LuaRuntime::findFirstObject(
    const std::string& type
)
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

    float x = static_cast<float>(
        luaL_checknumber(state, 2)
    );

    float y = static_cast<float>(
        luaL_checknumber(state, 3)
    );

    auto found = runtime->objectTypes_.find(type);

    if (found == runtime->objectTypes_.end())
        return luaL_error(state, "Object type does not exist.");

    if (runtime->currentScene_.empty())
        return luaL_error(state, "No active scene.");

    runtime->objects_.push_back({
        type, x, y
    });

    ObjectInstance* instance = &runtime->objects_.back();

    if (found->second.image && found->second.image->currentTexture())
    {
        SDL_GetTextureSize(
            found->second.image->currentTexture(),
            &instance->width,
            &instance->height
        );
    }

    auto callback = runtime->objectCreateCallbacks_.find(type);

    if (callback != runtime->objectCreateCallbacks_.end())
    {
        runtime->callObjectCallback(
            callback->second,
            instance
        );
    }

    return 0;
}

void LuaRuntime::destroyInstance(ObjectInstance* instance)
{
    if (!instance || instance->destroyed)
        return;

    instance->destroyed = true;

    auto callback = objectDestroyCallbacks_.find(instance->type);

    if (callback != objectDestroyCallbacks_.end())
    {
        callObjectCallback(
            callback->second,
            instance
        );
    }
}

int LuaRuntime::destroyObject(lua_State* state)
{
    auto* runtime = getRuntime(state);

    if (lua_istable(state, 1))
    {
        runtime->destroyInstance(
            runtime->resolveObject(state, 1)
        );

        return 0;
    }

    const char* type = luaL_checkstring(state, 1);

    std::vector<ObjectInstance*> matches;

    for (auto& instance : runtime->objects_)
    {
        if (instance.type == type && !instance.destroyed)
            matches.push_back(&instance);
    }

    for (auto* instance : matches)
        runtime->destroyInstance(instance);

    return 0;
}

int LuaRuntime::moveObject(lua_State* state)
{
    auto* runtime = getRuntime(state);

    float x = static_cast<float>(
        luaL_checknumber(state, 2)
    );

    float y = static_cast<float>(
        luaL_checknumber(state, 3)
    );

    if (lua_istable(state, 1))
    {
        auto* instance = runtime->resolveObject(state, 1);

        if (instance && !instance->destroyed)
        {
            instance->x += x * instance->horizontalDirection;
            instance->y += y * instance->verticalDirection;
        }

        return 0;
    }

    const char* type = luaL_checkstring(state, 1);

    for (auto& instance : runtime->objects_)
    {
        if (instance.type == type && !instance.destroyed)
        {
            instance.x += x * instance.horizontalDirection;
            instance.y += y * instance.verticalDirection;
        }
    }

    return 0;
}

int LuaRuntime::moveHorizontal(lua_State* state)
{
    auto* runtime = getRuntime(state);

    float amount = static_cast<float>(
        luaL_checknumber(state, 2)
    );

    if (lua_istable(state, 1))
    {
        auto* instance = runtime->resolveObject(state, 1);

        if (instance && !instance->destroyed)
            instance->x += amount * instance->horizontalDirection;

        return 0;
    }

    const char* type = luaL_checkstring(state, 1);

    for (auto& instance : runtime->objects_)
    {
        if (instance.type == type && !instance.destroyed)
            instance.x += amount * instance.horizontalDirection;
    }

    return 0;
}

int LuaRuntime::moveVertical(lua_State* state)
{
    auto* runtime = getRuntime(state);

    float amount = static_cast<float>(
        luaL_checknumber(state, 2)
    );

    if (lua_istable(state, 1))
    {
        auto* instance = runtime->resolveObject(state, 1);

        if (instance && !instance->destroyed)
            instance->y += amount * instance->verticalDirection;

        return 0;
    }

    const char* type = luaL_checkstring(state, 1);

    for (auto& instance : runtime->objects_)
    {
        if (instance.type == type && !instance.destroyed)
            instance.y += amount * instance.verticalDirection;
    }

    return 0;
}

int LuaRuntime::reverseHorizontal(lua_State* state)
{
    auto* runtime = getRuntime(state);

    if (lua_istable(state, 1))
    {
        auto* instance = runtime->resolveObject(state, 1);

        if (instance && !instance->destroyed)
            instance->horizontalDirection *= -1.0f;

        return 0;
    }

    const char* type = luaL_checkstring(state, 1);

    for (auto& instance : runtime->objects_)
    {
        if (instance.type == type && !instance.destroyed)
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

        if (instance && !instance->destroyed)
            instance->verticalDirection *= -1.0f;

        return 0;
    }

    const char* type = luaL_checkstring(state, 1);

    for (auto& instance : runtime->objects_)
    {
        if (instance.type == type && !instance.destroyed)
            instance.verticalDirection *= -1.0f;
    }

    return 0;
}

int LuaRuntime::setPosition(lua_State* state)
{
    auto* runtime = getRuntime(state);

    float x = static_cast<float>(
        luaL_checknumber(state, 2)
    );

    float y = static_cast<float>(
        luaL_checknumber(state, 3)
    );

    if (lua_istable(state, 1))
    {
        auto* instance = runtime->resolveObject(state, 1);

        if (instance && !instance->destroyed)
        {
            instance->x = x;
            instance->y = y;
        }

        return 0;
    }

    const char* type = luaL_checkstring(state, 1);

    for (auto& instance : runtime->objects_)
    {
        if (instance.type == type && !instance.destroyed)
        {
            instance.x = x;
            instance.y = y;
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

        return 0;
    }

    const char* type = luaL_checkstring(state, 1);

    for (auto& instance : runtime->objects_)
    {
        if (instance.type == type && !instance.destroyed)
            randomize(instance);
    }

    return 0;
}

void LuaRuntime::registerCallback(
    std::unordered_map<std::string, int>& callbacks,
    const std::string& key,
    int functionIndex,
    lua_State* source
)
{
    auto existing = callbacks.find(key);

    if (existing != callbacks.end())
    {
        luaL_unref(
            source,
            LUA_REGISTRYINDEX,
            existing->second
        );
    }

    lua_pushvalue(source, functionIndex);

    callbacks[key] = luaL_ref(
        source,
        LUA_REGISTRYINDEX
    );
}

int LuaRuntime::registerObjectCreate(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* type = luaL_checkstring(state, 1);
    luaL_checktype(state, 2, LUA_TFUNCTION);

    if (!runtime->objectTypes_.count(type))
        return luaL_error(state, "Unknown object type.");

    runtime->registerCallback(
        runtime->objectCreateCallbacks_,
        type,
        2,
        state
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

    runtime->registerCallback(
        runtime->objectDestroyCallbacks_,
        type,
        2,
        state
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

    runtime->registerCallback(
        runtime->objectUpdateCallbacks_,
        type,
        2,
        state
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
        return luaL_error(
            state,
            "Unknown collision object type."
        );
    }

    std::string key = std::string(first) + "|" + second;

    runtime->registerCallback(
        runtime->collisionCallbacks_,
        key,
        3,
        state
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

    std::string callbackKey =
        std::string(type) + "|" + key;

    runtime->registerCallback(
        runtime->objectKeyCallbacks_,
        callbackKey,
        3,
        state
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

    runtime->registerCallback(
        runtime->objectMouseCallbacks_,
        callbackKey,
        3,
        state
    );

    return 0;
}

bool LuaRuntime::taskAlreadyRunning(
    int reference,
    ObjectInstance* owner,
    ObjectInstance* other
) const
{
    for (const auto& task : tasks_)
    {
        if (task.callbackReference == reference &&
            task.owner == owner &&
            task.other == other)
        {
            return true;
        }
    }

    return false;
}

void LuaRuntime::startTask(
    int reference,
    ObjectInstance* owner,
    ObjectInstance* other,
    bool mainScript
)
{
    if (!state_ || reference == LUA_NOREF)
        return;

    if (!mainScript && taskAlreadyRunning(reference, owner, other))
        return;

    lua_State* thread = lua_newthread(state_);
    if (!thread)
        return;

    const int threadReference = luaL_ref(
        state_,
        LUA_REGISTRYINDEX
    );

    lua_rawgeti(state_, LUA_REGISTRYINDEX, reference);
    lua_xmove(state_, thread, 1);

    Task task;
    task.thread = thread;
    task.threadReference = threadReference;
    task.callbackReference = mainScript ? LUA_NOREF : reference;
    task.owner = owner;
    task.other = other;
    task.mainScript = mainScript;

    tasks_.push_back(std::move(task));
    auto iterator = std::prev(tasks_.end());

    if (!resumeTask(*iterator))
    {
        if (iterator->threadReference != LUA_NOREF)
        {
            luaL_unref(
                state_,
                LUA_REGISTRYINDEX,
                iterator->threadReference
            );
        }

        tasks_.erase(iterator);
    }
}

bool LuaRuntime::resumeTask(Task& task)
{
    // self and other are global object references, not callback parameters.
    // Save the caller's references so nested callbacks cannot overwrite them.
    lua_getglobal(task.thread, "self");
    const int previousSelf = luaL_ref(task.thread, LUA_REGISTRYINDEX);
    lua_getglobal(task.thread, "other");
    const int previousOther = luaL_ref(task.thread, LUA_REGISTRYINDEX);

    setObjectGlobals(task.thread, task.owner, task.other);

    int results = 0;
    const int status = lua_resume(
        task.thread,
        state_,
        0,
        &results
    );

    auto restoreGlobal = [&](const char* name, int reference)
    {
        if (reference == LUA_REFNIL)
            lua_pushnil(task.thread);
        else
            lua_rawgeti(task.thread, LUA_REGISTRYINDEX, reference);

        lua_setglobal(task.thread, name);

        if (reference >= 0)
            luaL_unref(state_, LUA_REGISTRYINDEX, reference);
    };

    restoreGlobal("self", previousSelf);
    restoreGlobal("other", previousOther);

    if (status == LUA_YIELD)
    {
        auto wait = requestedWaitFrames_.find(task.thread);
        task.waitFrames = wait != requestedWaitFrames_.end()
            ? std::max(1, wait->second)
            : 1;

        requestedWaitFrames_.erase(task.thread);
        // Do not clear the coroutine stack here. Lua manages yielded values
        // when lua_resume() is called again.
        return true;
    }

    const bool succeeded = status == LUA_OK;
    task.failed = !succeeded;
    if (!succeeded)
    {
        reportLuaError(task.thread, "Lua Task Error");
        if (task.mainScript)
            running_ = false;
    }

    if (task.mainScript && succeeded && !gameStarted_)
    {
        gameStarted_ = true;
        if (gameStartCallback_ != LUA_NOREF)
            callCallback(gameStartCallback_);
    }

    return false;
}

void LuaRuntime::callCallback(int reference)
{
    startTask(reference);
}

void LuaRuntime::callObjectCallback(
    int reference,
    ObjectInstance* owner,
    ObjectInstance* other
)
{
    startTask(reference, owner, other);
}

void LuaRuntime::reportLuaError(
    lua_State* state,
    const char* context
)
{
    const char* error = lua_tostring(state, -1);

    std::cerr
        << "Sao-1X "
        << context
        << ": "
        << (error ? error : "Unknown Lua error")
        << '\n';

    lua_pop(state, 1);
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

    lua_pushboolean(
        state,
        runtime->engine_.mouseDown(code)
    );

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

    runtime->scenes_.emplace(
        name,
        std::move(scene)
    );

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

    ImageAsset* image = runtime->loadImage(path);

    if (!image)
        return luaL_error(
            state,
            "Could not load scene background."
        );

    found->second.background = image;

    return 0;
}

int LuaRuntime::changeScene(lua_State* state)
{
    auto* runtime = getRuntime(state);

    const char* name = luaL_checkstring(state, 1);

    if (!runtime->scenes_.count(name))
        return luaL_error(state, "Scene does not exist.");

    std::vector<ObjectInstance*> oldObjects;

    for (auto& instance : runtime->objects_)
    {
        if (!instance.destroyed)
            oldObjects.push_back(&instance);
    }

    for (auto* instance : oldObjects)
        runtime->destroyInstance(instance);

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

    runtime->registerCallback(
        runtime->sceneEnterCallbacks_,
        name,
        2,
        state
    );

    return 0;
}

int LuaRuntime::waitFrames(lua_State* state)
{
    auto* runtime = getRuntime(state);

    lua_Integer frames = luaL_checkinteger(state, 1);

    if (frames < 0 || frames > 10000000)
        return luaL_error(state, "Invalid wait duration.");

    if (!lua_isyieldable(state))
    {
        return luaL_error(
            state,
            "game.wait must run inside a Sao-1X script or callback."
        );
    }

    runtime->requestedWaitFrames_[state] =
        static_cast<int>(frames);

    return lua_yieldk(
        state,
        0,
        static_cast<lua_KContext>(frames),
        waitContinuation
    );
}

int LuaRuntime::waitContinuation(
    lua_State*,
    int,
    lua_KContext
)
{
    return 0;
}

int LuaRuntime::endGame(lua_State* state)
{
    auto* runtime = getRuntime(state);

    runtime->running_ = false;

    return 0;
}

void LuaRuntime::processTasks()
{
    // Only process tasks that existed at the start of this frame. Tasks
    // created while a coroutine resumes begin advancing next frame.
    std::size_t tasksToProcess = tasks_.size();
    auto iterator = tasks_.begin();

    while (iterator != tasks_.end() && tasksToProcess > 0)
    {
        auto current = iterator++;
        --tasksToProcess;

        if (current->waitFrames > 0)
        {
            --current->waitFrames;
            if (current->waitFrames > 0)
                continue;
        }

        if (resumeTask(*current))
            continue;

        if (current->threadReference != LUA_NOREF)
        {
            luaL_unref(
                state_,
                LUA_REGISTRYINDEX,
                current->threadReference
            );
        }

        tasks_.erase(current);
    }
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
                callObjectCallback(
                    callback->second,
                    &*first,
                    &*second
                );
            }
            else
            {
                callback = collisionCallbacks_.find(reverse);

                if (callback != collisionCallbacks_.end())
                {
                    callObjectCallback(
                        callback->second,
                        &*second,
                        &*first
                    );
                }
            }
        }
    }
}

void LuaRuntime::processKeyboard()
{
    std::vector<std::pair<int, ObjectInstance*>> pending;

    for (auto& instance : objects_)
    {
        if (instance.destroyed)
            continue;

        const std::string prefix = instance.type + "|";

        for (const auto& entry : objectKeyCallbacks_)
        {
            if (entry.first.rfind(prefix, 0) != 0)
                continue;

            const std::string key =
                entry.first.substr(prefix.size());

            SDL_Scancode code =
                SDL_GetScancodeFromName(key.c_str());

            if (code != SDL_SCANCODE_UNKNOWN &&
                engine_.keyDown(code))
            {
                pending.emplace_back(
                    entry.second,
                    &instance
                );
            }
        }
    }

    for (const auto& entry : pending)
    {
        if (!entry.second->destroyed)
        {
            callObjectCallback(
                entry.first,
                entry.second
            );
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

    std::vector<std::pair<int, ObjectInstance*>> pending;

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
            {
                pending.emplace_back(
                    callback->second,
                    &instance
                );
            }
        }

        if (rightPressed)
        {
            auto callback = objectMouseCallbacks_.find(
                instance.type + "|right"
            );

            if (callback != objectMouseCallbacks_.end())
            {
                pending.emplace_back(
                    callback->second,
                    &instance
                );
            }
        }
    }

    for (const auto& entry : pending)
    {
        if (!entry.second->destroyed)
        {
            callObjectCallback(
                entry.first,
                entry.second
            );
        }
    }

    previousMouseX_ = x;
    previousMouseY_ = y;

    previousLeftMouse_ = left;
    previousRightMouse_ = right;
}

void LuaRuntime::cleanupDestroyedObjects()
{
    for (auto iterator = objects_.begin(); iterator != objects_.end();)
    {
        if (!iterator->destroyed)
        {
            ++iterator;
            continue;
        }

        bool inUse = false;

        for (const auto& task : tasks_)
        {
            if (task.owner == &*iterator ||
                task.other == &*iterator)
            {
                inUse = true;
                break;
            }
        }

        if (inUse)
            ++iterator;
        else
            iterator = objects_.erase(iterator);
    }
}

void LuaRuntime::update()
{
    if (!running_)
        return;

    ++frameCounter_;
    updateImageAssets(SDL_GetTicks());

    // Advance waiting coroutines exactly once per rendered frame.
    processTasks();

    if (!running_)
        return;

    processKeyboard();
    processMouse();

    std::vector<std::pair<int, ObjectInstance*>> pending;

    for (auto& instance : objects_)
    {
        if (instance.destroyed)
            continue;

        auto callback = objectUpdateCallbacks_.find(instance.type);
        if (callback != objectUpdateCallbacks_.end())
        {
            pending.emplace_back(
                callback->second,
                &instance
            );
        }
    }

    for (const auto& entry : pending)
    {
        if (!entry.second->destroyed)
        {
            callObjectCallback(
                entry.first,
                entry.second
            );
        }
    }

    processCollisions();
    cleanupDestroyedObjects();
}

void LuaRuntime::render(
    SDL_Renderer* renderer,
    int width,
    int height
)
{
    if (!currentScene_.empty())
    {
        auto scene = scenes_.find(currentScene_);

        if (scene != scenes_.end())
        {
            if (scene->second.background && scene->second.background->currentTexture())
            {
                SDL_FRect destination{
                    0.0f,
                    0.0f,
                    static_cast<float>(width),
                    static_cast<float>(height)
                };

                SDL_RenderTexture(
                    renderer,
                    scene->second.background->currentTexture(),
                    nullptr,
                    &destination
                );
            }

            for (const auto& instance : objects_)
            {
                if (instance.destroyed)
                    continue;

                auto type = objectTypes_.find(instance.type);

                if (type == objectTypes_.end() ||
                    !type->second.image ||
                    !type->second.image->currentTexture())
                {
                    continue;
                }

                SDL_FRect destination{
                    instance.x,
                    instance.y,
                    instance.width,
                    instance.height
                };

                SDL_RenderTexture(
                    renderer,
                    type->second.image->currentTexture(),
                    nullptr,
                    &destination
                );
            }
        }
    }

    renderOverlays(renderer, width, height);
}

void LuaRuntime::renderOverlays(
    SDL_Renderer* renderer,
    int width,
    int height
)
{
    const Uint64 now = SDL_GetTicks();

    auto drawPanel = [&](const SDL_FRect& panel)
    {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 220);
        SDL_RenderFillRect(renderer, &panel);
        SDL_SetRenderDrawColor(renderer, 220, 220, 220, 255);
        SDL_RenderRect(renderer, &panel);
    };

    auto wrapText = [](const std::string& source, std::size_t maxCharacters)
    {
        std::vector<std::string> lines;
        std::istringstream words(source);
        std::string word;
        std::string line;

        if (maxCharacters == 0)
            maxCharacters = 1;

        while (words >> word)
        {
            if (word.size() > maxCharacters)
            {
                if (!line.empty())
                {
                    lines.push_back(line);
                    line.clear();
                }

                for (std::size_t offset = 0; offset < word.size(); offset += maxCharacters)
                    lines.push_back(word.substr(offset, maxCharacters));
                continue;
            }

            if (line.empty())
                line = word;
            else if (line.size() + 1 + word.size() <= maxCharacters)
                line += " " + word;
            else
            {
                lines.push_back(line);
                line = word;
            }
        }

        if (!line.empty())
            lines.push_back(line);
        if (lines.empty())
            lines.emplace_back();
        return lines;
    };

    if (highScoresVisible_ && now < highScoresExpiresAt_)
    {
        const float panelWidth = static_cast<float>(std::min(420, std::max(220, width - 32)));
        const float panelHeight = 224.0f;
        SDL_FRect panel{
            (static_cast<float>(width) - panelWidth) * 0.5f,
            (static_cast<float>(height) - panelHeight) * 0.5f,
            panelWidth,
            panelHeight
        };

        drawPanel(panel);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderDebugText(renderer, panel.x + 16.0f, panel.y + 16.0f, "HIGH SCORES");
        SDL_SetRenderDrawColor(renderer, 210, 210, 210, 255);

        if (highScores_.empty())
        {
            SDL_RenderDebugText(renderer, panel.x + 16.0f, panel.y + 44.0f, "No scores recorded yet.");
        }
        else
        {
            const std::size_t count = std::min<std::size_t>(10, highScores_.size());
            for (std::size_t index = 0; index < count; ++index)
            {
                std::ostringstream line;
                line << (index + 1) << ".  " << std::setprecision(12) << highScores_[index];
                SDL_RenderDebugText(
                    renderer,
                    panel.x + 16.0f,
                    panel.y + 42.0f + static_cast<float>(index) * 16.0f,
                    line.str().c_str()
                );
            }
        }

        SDL_RenderDebugText(renderer, panel.x + 16.0f, panel.y + panelHeight - 20.0f, "LOCAL HIGH-SCORE TABLE");
    }
    else if (!messageText_.empty() && now < messageExpiresAt_)
    {
        const float panelWidth = static_cast<float>(std::min(620, std::max(220, width - 32)));
        const std::size_t maxCharacters = static_cast<std::size_t>(std::max(12.0f, (panelWidth - 40.0f) / 8.0f));
        const auto lines = wrapText(messageText_, maxCharacters);
        const float panelHeight = std::min(
            static_cast<float>(height - 24),
            64.0f + static_cast<float>(lines.size()) * 14.0f
        );

        SDL_FRect panel{
            (static_cast<float>(width) - panelWidth) * 0.5f,
            (static_cast<float>(height) - panelHeight) * 0.5f,
            panelWidth,
            panelHeight
        };

        drawPanel(panel);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderDebugText(renderer, panel.x + 16.0f, panel.y + 16.0f, "MESSAGE");
        SDL_SetRenderDrawColor(renderer, 225, 225, 225, 255);

        for (std::size_t index = 0; index < lines.size(); ++index)
        {
            SDL_RenderDebugText(
                renderer,
                panel.x + 16.0f,
                panel.y + 40.0f + static_cast<float>(index) * 14.0f,
                lines[index].c_str()
            );
        }
    }
}

bool LuaRuntime::runFile(const std::string& filename)
{
    if (!state_)
        return false;

    if (luaL_loadfile(state_, filename.c_str()) != LUA_OK)
    {
        std::cerr
            << "\nSao-1X Lua Error:\n"
            << lua_tostring(state_, -1)
            << '\n';

        lua_pop(state_, 1);
        return false;
    }

    lua_State* thread = lua_newthread(state_);
    if (!thread)
        return false;

    const int threadReference = luaL_ref(
        state_,
        LUA_REGISTRYINDEX
    );

    lua_xmove(state_, thread, 1);

    Task task;
    task.thread = thread;
    task.threadReference = threadReference;
    task.mainScript = true;

    tasks_.push_back(std::move(task));
    auto iterator = std::prev(tasks_.end());

    bool yielded = resumeTask(*iterator);
    bool succeeded = !iterator->failed;

    if (!yielded)
    {
        luaL_unref(
            state_,
            LUA_REGISTRYINDEX,
            iterator->threadReference
        );
        tasks_.erase(iterator);
    }

    return yielded || succeeded;
}
