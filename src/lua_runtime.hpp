#pragma once

#include "engine.hpp"

#include <SDL3_image/SDL_image.h>
#include <lua.hpp>

#include <list>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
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

    float width = 0.0f;
    float height = 0.0f;

    float velocityX = 0.0f;
    float velocityY = 0.0f;

    bool destroyed = false;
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
    static int registerStart(lua_State* state);
    static int registerUpdate(lua_State* state);
    static int waitFrames(lua_State* state);
    static int endGame(lua_State* state);

    static int createObjectType(lua_State* state);
    static int setObjectImage(lua_State* state);
    static int spawnObject(lua_State* state);
    static int registerObjectCreate(lua_State* state);
    static int registerObjectDestroy(lua_State* state);
    static int registerObjectUpdate(lua_State* state);
    static int registerObjectCollision(lua_State* state);
    static int registerMouseClick(lua_State* state);
    static int registerKeyHeld(lua_State* state);

    static int moveObject(lua_State* state);
    static int moveHorizontal(lua_State* state);
    static int moveVertical(lua_State* state);
    static int reverseHorizontal(lua_State* state);
    static int reverseVertical(lua_State* state);
    static int setObjectPosition(lua_State* state);
    static int getObjectPosition(lua_State* state);
    static int setRandomPosition(lua_State* state);
    static int destroyObject(lua_State* state);
    static int setObjectSize(lua_State* state);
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
    void callObjectCallback(
        int reference,
        ObjectInstance* instance
    );

    void invokeStart();
    void processObjectUpdates(double deltaTime);
    void processCollisions();
    void processKeyboard();
    void processMouse();

    SDL_Texture* loadImage(const std::string& path);

    ObjectInstance* getTarget(lua_State* state, int index);
    std::vector<ObjectInstance*> getTargets(
        lua_State* state,
        int index
    );

    void destroyInstance(ObjectInstance* instance);
    void clearObjects();

    bool getBounds(
        const ObjectInstance& instance,
        SDL_FRect& bounds
    ) const;

    bool objectsOverlap(
        const ObjectInstance& first,
        const ObjectInstance& second
    ) const;

    void cleanupDestroyed();

    lua_State* state_ = nullptr;
    lua_State* scriptThread_ = nullptr;

    GameConfig& config_;
    Engine& engine_;

    std::unordered_map<std::string, ObjectType> objectTypes_;
    std::unordered_map<std::string, SceneData> scenes_;

    std::unordered_map<std::string, int> objectCreateCallbacks_;
    std::unordered_map<std::string, int> objectDestroyCallbacks_;
    std::unordered_map<std::string, int> objectUpdateCallbacks_;
    std::unordered_map<std::string, int> mouseClickCallbacks_;
    std::unordered_map<std::string, int> keyHeldCallbacks_;
    std::unordered_map<std::string, int> sceneEnterCallbacks_;

    std::unordered_map<std::string, int> collisionCallbacks_;

    std::unordered_map<std::string, SDL_Texture*> imageCache_;

    std::list<ObjectInstance> objects_;

    std::string currentScene_;

    ObjectInstance* currentInstance_ = nullptr;

    int startCallback_ = LUA_NOREF;
    int updateCallback_ = LUA_NOREF;

    bool started_ = false;
    bool running_ = true;

    int waitFramesRemaining_ = 0;

    std::unordered_set<std::string> previousCollisions_;
    std::unordered_set<std::string> previousKeys_;

    bool previousLeftMouse_ = false;
    bool previousRightMouse_ = false;
    bool previousMiddleMouse_ = false;
};
