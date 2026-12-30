#pragma once

#include "engine.hpp"

#include <SDL3_image/SDL_image.h>
#include <SDL3_mixer/SDL_mixer.h>
#include <lua.hpp>

#include <cstdint>
#include <list>
#include <string>
#include <unordered_map>
#include <vector>

struct ImageAsset
{
    std::vector<SDL_Texture*> frames;
    std::vector<int> frameDelays;
    std::size_t currentFrame = 0;
    Uint64 lastFrameTime = 0;

    SDL_Texture* currentTexture() const
    {
        return frames.empty() ? nullptr : frames[currentFrame % frames.size()];
    }
};

struct ObjectType
{
    std::string name;
    ImageAsset* image = nullptr;
};

struct ObjectInstance
{
    std::string type;

    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;

    float horizontalDirection = 1.0f;
    float verticalDirection = 1.0f;

    bool destroyed = false;
};

struct SceneData
{
    std::string name;
    ImageAsset* background = nullptr;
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
    bool isRunning() const { return running_; }

    void update();
    void render(SDL_Renderer* renderer, int width, int height);

private:
    struct Task
    {
        lua_State* thread = nullptr;
        int threadReference = LUA_NOREF;
        int waitFrames = 0;
        int callbackReference = LUA_NOREF;
        ObjectInstance* owner = nullptr;
        ObjectInstance* other = nullptr;
        bool mainScript = false;
        bool failed = false;
    };

    static LuaRuntime* getRuntime(lua_State* state);

    static int setWidth(lua_State* state);
    static int setHeight(lua_State* state);
    static int setFramerate(lua_State* state);
    static int registerGameStart(lua_State* state);
    static int setScore(lua_State* state);
    static int addScore(lua_State* state);
    static int showHighScores(lua_State* state);
    static int playAudio(lua_State* state);
    static int showMessage(lua_State* state);

    static int createObjectType(lua_State* state);
    static int setObjectImage(lua_State* state);
    static int spawnObject(lua_State* state);
    static int destroyObject(lua_State* state);

    static int moveObject(lua_State* state);
    static int moveHorizontal(lua_State* state);
    static int moveVertical(lua_State* state);
    static int reverseHorizontal(lua_State* state);
    static int reverseVertical(lua_State* state);
    static int setPosition(lua_State* state);
    static int setRandomPosition(lua_State* state);

    static int registerObjectCreate(lua_State* state);
    static int registerObjectDestroy(lua_State* state);
    static int registerObjectUpdate(lua_State* state);
    static int registerCollision(lua_State* state);
    static int registerKeyHeld(lua_State* state);
    static int registerMouseClick(lua_State* state);

    static int keyDown(lua_State* state);
    static int mouseDown(lua_State* state);
    static int mouseX(lua_State* state);
    static int mouseY(lua_State* state);

    static int createScene(lua_State* state);
    static int setSceneBackground(lua_State* state);
    static int changeScene(lua_State* state);
    static int registerSceneEnter(lua_State* state);

    static int waitFrames(lua_State* state);
    static int waitContinuation(lua_State* state, int status, lua_KContext context);
    static int endGame(lua_State* state);

    void registerGameFunctions();
    void registerObjectFunctions();
    void registerSceneFunctions();
    void registerInputFunctions();
    void registerScoreFunctions();
    void registerAudioFunctions();
    void registerMessageFunctions();

    void registerCallback(
        std::unordered_map<std::string, int>& callbacks,
        const std::string& key,
        int functionIndex,
        lua_State* source
    );

    void startTask(
        int reference,
        ObjectInstance* owner = nullptr,
        ObjectInstance* other = nullptr,
        bool mainScript = false
    );

    bool resumeTask(Task& task);
    bool taskAlreadyRunning(
        int reference,
        ObjectInstance* owner,
        ObjectInstance* other
    ) const;

    void callCallback(int reference);
    void callObjectCallback(
        int reference,
        ObjectInstance* owner,
        ObjectInstance* other = nullptr
    );

    void processTasks();
    void cleanupDestroyedObjects();
    void destroyInstance(ObjectInstance* instance);
    void processCollisions();
    void processKeyboard();
    void processMouse();

    ObjectInstance* resolveObject(lua_State* state, int index);
    ObjectInstance* findFirstObject(const std::string& type);

    ImageAsset* loadImage(const std::string& path);
    void updateImageAssets(Uint64 currentTime);
    void setObjectGlobals(lua_State* thread, ObjectInstance* owner, ObjectInstance* other);
    void reportLuaError(lua_State* state, const char* context);

    void loadHighScores();
    void saveHighScores() const;
    void renderOverlays(SDL_Renderer* renderer, int width, int height);

    lua_State* state_ = nullptr;
    GameConfig& config_;
    Engine& engine_;

    MIX_Mixer* audioMixer_ = nullptr;
    bool audioInitialized_ = false;
    std::unordered_map<std::string, MIX_Audio*> audioCache_;

    double currentScore_ = 0.0;
    std::vector<double> highScores_;
    bool highScoresLoaded_ = false;

    std::string messageText_;
    Uint64 messageExpiresAt_ = 0;
    bool highScoresVisible_ = false;
    Uint64 highScoresExpiresAt_ = 0;

    std::unordered_map<std::string, ObjectType> objectTypes_;
    std::unordered_map<std::string, SceneData> scenes_;

    std::unordered_map<std::string, int> objectCreateCallbacks_;
    std::unordered_map<std::string, int> objectDestroyCallbacks_;
    std::unordered_map<std::string, int> objectUpdateCallbacks_;
    std::unordered_map<std::string, int> objectKeyCallbacks_;
    std::unordered_map<std::string, int> objectMouseCallbacks_;
    std::unordered_map<std::string, int> collisionCallbacks_;
    std::unordered_map<std::string, int> sceneEnterCallbacks_;

    std::unordered_map<std::string, ImageAsset> imageCache_;
    std::list<ObjectInstance> objects_;
    std::list<Task> tasks_;
    std::unordered_map<lua_State*, int> requestedWaitFrames_;

    std::string currentScene_;
    int gameStartCallback_ = LUA_NOREF;
    int frameCounter_ = 0;
    bool running_ = true;
    bool gameStarted_ = false;
    float previousMouseX_ = 0.0f;
    float previousMouseY_ = 0.0f;
    bool previousLeftMouse_ = false;
    bool previousRightMouse_ = false;
};
