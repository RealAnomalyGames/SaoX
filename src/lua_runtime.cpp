#include "lua_runtime.hpp"

#include <iostream>

LuaRuntime::LuaRuntime(GameConfig& config)
    : config_(config)
{
}

LuaRuntime::~LuaRuntime()
{
    if (state_)
    {
        lua_close(state_);
        state_ = nullptr;
    }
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

int LuaRuntime::setWidth(lua_State* state)
{
    auto* runtime = static_cast<LuaRuntime*>(
        lua_touserdata(state, lua_upvalueindex(1))
    );

    lua_Integer value = luaL_checkinteger(state, 1);

    if (value < 1 || value > 16384)
    {
        return luaL_error(
            state,
            "game.width must be between 1 and 16384."
        );
    }

    runtime->config_.width = static_cast<int>(value);

    return 0;
}

int LuaRuntime::setHeight(lua_State* state)
{
    auto* runtime = static_cast<LuaRuntime*>(
        lua_touserdata(state, lua_upvalueindex(1))
    );

    lua_Integer value = luaL_checkinteger(state, 1);

    if (value < 1 || value > 16384)
    {
        return luaL_error(
            state,
            "game.height must be between 1 and 16384."
        );
    }

    runtime->config_.height = static_cast<int>(value);

    return 0;
}

int LuaRuntime::setFramerate(lua_State* state)
{
    auto* runtime = static_cast<LuaRuntime*>(
        lua_touserdata(state, lua_upvalueindex(1))
    );

    lua_Integer value = luaL_checkinteger(state, 1);

    if (value < 1 || value > 1000)
    {
        return luaL_error(
            state,
            "game.framerate must be between 1 and 1000."
        );
    }

    runtime->config_.framerate = static_cast<int>(value);

    return 0;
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
