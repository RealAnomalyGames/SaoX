#pragma once

#include "engine.hpp"

#include <SDL3_image/SDL_image.h>
#include <lua.hpp>

#include <string>
#include <unordered_map>
#include <vector>

struct ObjectType
{
    std::string name;
    SDL_Texture* image = nullptr;
};

struct ObjectInstance
{
    std::string type;
    float x = 0.0f;
    float y = 0.0f;
};

struct SceneData
{
    std::string name;
    SDL_Texture* background = nullptr;
};

class LuaRuntime
{
public:
    LuaRuntime(GameConfig& config, Engine& engine);
    ~LuaRuntime();

    LuaRuntime(const LuaRuntime&) = delete;
    LuaRuntime& operator=(const LuaRuntime&) = delete;

    bool initialize();
    bool runFile(const std::string& filename);

    void render(
        SDL_Renderer* renderer,
        int width,
        int height
    );

private:
    static LuaRuntime* getRuntime(lua_State* state);

    static int setWidth(lua_State* state);
    static int setHeight(lua_State* state);
    static int setFramerate(lua_State* state);

    static int createObjectType(lua_State* state);
    static int setObjectImage(lua_State* state);
    static int spawnObject(lua_State* state);
    static int registerObjectCreate(lua_State* state);
    static int registerObjectDestroy(lua_State* state);

    static int createScene(lua_State* state);
    static int setSceneBackground(lua_State* state);
    static int changeScene(lua_State* state);
    static int registerSceneEnter(lua_State* state);

    void registerGameFunctions();
    void registerObjectFunctions();
    void registerSceneFunctions();

    void callCallback(int reference);

    SDL_Texture* loadImage(const std::string& path);

    lua_State* state_ = nullptr;

    GameConfig& config_;
    Engine& engine_;

    std::unordered_map<std::string, ObjectType> objectTypes_;
    std::unordered_map<std::string, SceneData> scenes_;

    std::unordered_map<std::string, int> objectCreateCallbacks_;
    std::unordered_map<std::string, int> objectDestroyCallbacks_;
    std::unordered_map<std::string, int> sceneEnterCallbacks_;

    std::unordered_map<std::string, SDL_Texture*> imageCache_;

    std::vector<ObjectInstance> objects_;

    std::string currentScene_;
};
