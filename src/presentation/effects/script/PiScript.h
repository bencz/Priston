//---------------------------------------------------------------------------------- 
//  FIleName : PiScript.h
//                     
//	Class Name:	PiScript Class
//
//  Desc: Lua Script 처리를 한다.
//
//----------------------------------------------------------------------------------
#ifndef _PI_SCRIPT_
#define _PI_SCRIPT_
#pragma once

#include "presentation/effects/controllers/HoNewEffectHeader.h"

extern "C"
{
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

class PiScript
{
public:
	PiScript(void);
	~PiScript(void);

private:
	lua_State *m_pLuaState;
private:
	void RegisterCommand(lua_State *state);
    void RegisterFunction(lua_CFunction fn, const char* name);

public:
	bool RunScriptFile(const char *fileName);
    bool RunScriptBuffer(const char *buffer);
};

#endif
