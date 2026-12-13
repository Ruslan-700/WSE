#pragma once

#include "WSE.h"
#include <algorithm>

enum lTypeF
{
	lNone			= 0x0000,
	lNil			= 0x0001,
	lBool			= 0x0002,
	lLightUserData	= 0x0004,
	lNum			= 0x0008,
	lStr			= 0x0010,
	lTable			= 0x0020,
	lFunc			= 0x0040,
	lUserData		= 0x0080,
	lThread			= 0x0100,
	lPos			= 0x0200,
	lCdata			= 0x0400,
	lAny			= 0xFFFF,
};

enum triggerPart : int
{
	condition,
	consequence
};

void gPrint(const char *msg);
void gPrint(const std::string &s);
void gPrintf(const char *format, ...);
void gPrintf(std::string format, ...); // by value: va_start rejects a reference parameter on newer toolchains
int traceback(lua_State *L);
void printLastLuaError(lua_State *L, const char *fileName = NULL, HANDLE hFile = INVALID_HANDLE_VALUE);

void removeChar(std::string &str, char c);
void delBlank(std::string &str);
void discardComment(std::string &str);
template<typename Out>
void split(const std::string &s, char delim, bool skipEmpty, Out result);
std::vector<std::string> split(const std::string &s, char delim, bool skipEmpty);
size_t countChar(const std::string &s, char c);

bool str_starts_with(const char* str, const char* start, bool case_insensitive = false);
char* sandbox_path(const char* path, int is_read_only);
void setOperandToLocalVar(__int64 &operand, int localsIndex);
int checkLArgs(lua_State *L, int minCount, int maxCount, ...);
int getTemplateNo(const char *id);
int getItemKindNo(const char *id);
int getScenePropNo(const char *id);
void printStack(lua_State *L);
void checkStackIndex(WSELuaOperationsContext *context, int index);

bool lIsVec3(lua_State *L, int index);
bool lIsRot(lua_State *L, int index);
bool lIsPos(lua_State *L, int index);
bool lIsTrue(lua_State *L, int index);

rgl::vector4 lToVec3(lua_State *L, int index);
rgl::orientation lToRot(lua_State *L, int index);
rgl::matrix lToPos(lua_State *L, int index);
void lToPsysKeyPair(lua_State *L, int index, rgl::particle_system_key pair[2]);
int lToTemplateNo(lua_State *L, int index);
int lToItemNo(lua_State *L, int index);
int lToScenePropNo(lua_State *L, int index);

void lPushVec3(lua_State *L, const rgl::vector4 &vec);
void lPushRot(lua_State *L, const rgl::orientation &rot);
void lPushPos(lua_State *L, const rgl::matrix &pos);

void lFillTrigger(lua_State *L, wb::trigger &trigger, bool consequences, int first_interval_stack_idx, rgl::timer_kind timer = rgl::timer_kind::app);
void lFillSimpleTrigger(lua_State *L, wb::simple_trigger &trigger, int interval_stack_idx, rgl::timer_kind timer = rgl::timer_kind::app);

void loadGameConstantsFromFile(std::string filePath, std::vector<gameConstTable> &gameConstTables, std::string name);

void checkTableStructure(lua_State *L, int sIndex, std::string structure);

std::string load_resource_str(LPSTR lpName);
std::string GetLastErrorAsString();