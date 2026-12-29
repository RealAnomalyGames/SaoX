
#pragma once

#include "engine.hpp"

#include <lua.hpp>

#include <string>

class LuaRuntime
{
public:
    explicit LuaRuntime(GameConfig& config);
    ~LuaRuntime();

    LuaRuntime(const LuaRuntime&) = delete;
    LuaRuntime& operator=(const LuaRuntime&) = delete;

    bool initialize();
    bool runFile(const std::string& filename);

private:
    static int setWidth(lua_State* state);
    static int setHeight(lua_State* state);
    static int setFramerate(lua_State* state);

    void registerGameFunctions();

    lua_State* state_ = nullptr;
    GameConfig& config_;
};
