#pragma once

#include "engine.hpp"

#include <SDL3_image/SDL_image.h>
#include <lua.hpp>

#include <cstdint>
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
    std::uint64_t id = 0;
    std::string type;

    float x = 0.0f;
    float y = 0.0f;

    float width = 0.0f;
    float height = 0.0f;
};

struct SceneData
{
    std::string name;
    SDL_Texture* background = nullptr;
};

struct FrameWait
{
    int framesRemaining = 0;
    int callbackReference = LUA_NOREF;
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

    void update(double deltaTime);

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
    static int registerUpdate(lua_State* state);
    static int waitFrames(lua_State* state);

    static int createObjectType(lua_State* state);
    static int setObjectImage(lua_State* state);
    static int spawnObject(lua_State* state);
    static int registerObjectCreate(lua_State* state);
    static int registerObjectDestroy(lua_State* state);

    static int moveObject(lua_State* state);
    static int setObjectPosition(lua_State* state);
    static int getObjectPosition(lua_State* state);
    static int destroyObject(lua_State* state);
    static int setObjectSize(lua_State* state);
    static int registerCollision(lua_State* state);
    static int checkCollision(lua_State* state);

    static int keyDown(lua_State* state);
    static int mouseX(lua_State* state);
    static int mouseY(lua_State* state);
    static int mouseDown(lua_State* state);

    static int createScene(lua_State* state);
    static int setSceneBackground(lua_State* state);
    static int changeScene(lua_State* state);
    static int registerSceneEnter(lua_State* state);

    void registerGameFunctions();
    void registerObjectFunctions();
    void registerSceneFunctions();
    void registerInputFunctions();

    void callCallback(int reference);
    void callCallback(int reference, lua_Integer value);
    void callCallback(
        int reference,
        lua_Integer id,
        lua_Number x,
        lua_Number y
    );
    void callCallback(int reference, lua_Number value);

    SDL_Texture* loadImage(const std::string& path);

    ObjectInstance* findObject(std::uint64_t id);
    const ObjectInstance* findObject(std::uint64_t id) const;

    void destroyObjectInternal(std::uint64_t id);
    void clearObjects();

    bool getBounds(
        const ObjectInstance& instance,
        SDL_FRect& bounds
    ) const;

    bool objectsOverlap(
        const ObjectInstance& first,
        const ObjectInstance& second
    ) const;

    void processCollisions();

    lua_State* state_ = nullptr;

    GameConfig& config_;
    Engine& engine_;

    std::unordered_map<std::string, ObjectType> objectTypes_;
    std::unordered_map<std::string, SceneData> scenes_;

    std::unordered_map<std::string, int> objectCreateCallbacks_;
    std::unordered_map<std::string, int> objectDestroyCallbacks_;
    std::unordered_map<std::string, int> sceneEnterCallbacks_;

    std::unordered_map<std::uint64_t, int> collisionCallbacks_;

    std::unordered_map<std::string, SDL_Texture*> imageCache_;

    std::vector<ObjectInstance> objects_;
    std::vector<FrameWait> frameWaits_;

    std::string currentScene_;

    std::uint64_t nextObjectId_ = 1;

    int updateCallback_ = LUA_NOREF;
};
