#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*xcommand_t)(void);

void Cbuf_Init(void);
void Cbuf_AddText(const char* text);
void Cbuf_InsertText(const char* text);
void Cbuf_Execute(void);

void Cmd_Init(void);
void Cmd_AddCommand(const char* cmd_name, xcommand_t function);
void Cmd_RemoveCommand(const char* cmd_name);
int  Cmd_Argc(void);
const char* Cmd_Argv(int arg);
void Cmd_ExecuteString(const char* text);

#ifdef __cplusplus
}
#endif
