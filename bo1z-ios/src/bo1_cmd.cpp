#include "bo1_cmd.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define MAX_CMD_BUFFER 16384
#define MAX_COMMANDS 256
#define MAX_ARGS 32

typedef struct {
    char name[64];
    xcommand_t function;
} cmd_function_t;

static char s_cmd_text[MAX_CMD_BUFFER];
static int s_cmd_text_len = 0;

static cmd_function_t s_commands[MAX_COMMANDS];
static int s_num_commands = 0;

static int s_cmd_argc = 0;
static char s_cmd_argv[MAX_ARGS][128];

void Cbuf_Init(void) {
    s_cmd_text_len = 0;
    s_cmd_text[0] = 0;
}

void Cbuf_AddText(const char* text) {
    if (!text) return;
    int len = (int)strlen(text);
    if (s_cmd_text_len + len >= MAX_CMD_BUFFER - 1) {
        fprintf(stderr, "[BO1 CMD] Cbuf_AddText: Buffer de comando cheio!\n");
        return;
    }
    memcpy(s_cmd_text + s_cmd_text_len, text, len);
    s_cmd_text_len += len;
    s_cmd_text[s_cmd_text_len] = 0;
}

void Cbuf_InsertText(const char* text) {
    if (!text) return;
    int len = (int)strlen(text);
    if (s_cmd_text_len + len >= MAX_CMD_BUFFER - 1) return;
    memmove(s_cmd_text + len, s_cmd_text, s_cmd_text_len + 1);
    memcpy(s_cmd_text, text, len);
    s_cmd_text_len += len;
}

void Cmd_Init(void) {
    s_num_commands = 0;
    Cbuf_Init();
}

void Cmd_AddCommand(const char* cmd_name, xcommand_t function) {
    if (!cmd_name || !function) return;
    if (s_num_commands >= MAX_COMMANDS) {
        fprintf(stderr, "[BO1 CMD] Cmd_AddCommand: Limite de comandos excedido!\n");
        return;
    }
    for (int i = 0; i < s_num_commands; i++) {
        if (strcmp(s_commands[i].name, cmd_name) == 0) {
            s_commands[i].function = function;
            return;
        }
    }
    strncpy(s_commands[s_num_commands].name, cmd_name, 63);
    s_commands[s_num_commands].name[63] = 0;
    s_commands[s_num_commands].function = function;
    s_num_commands++;
}

void Cmd_RemoveCommand(const char* cmd_name) {
    for (int i = 0; i < s_num_commands; i++) {
        if (strcmp(s_commands[i].name, cmd_name) == 0) {
            s_commands[i] = s_commands[s_num_commands - 1];
            s_num_commands--;
            return;
        }
    }
}

int Cmd_Argc(void) {
    return s_cmd_argc;
}

const char* Cmd_Argv(int arg) {
    if (arg < 0 || arg >= s_cmd_argc) return "";
    return s_cmd_argv[arg];
}

void Cmd_ExecuteString(const char* text) {
    if (!text || !text[0]) return;

    // Tokenizar linha de comando
    s_cmd_argc = 0;
    char buffer[512];
    strncpy(buffer, text, 511);
    buffer[511] = 0;

    char* token = strtok(buffer, " \t\r\n");
    while (token && s_cmd_argc < MAX_ARGS) {
        strncpy(s_cmd_argv[s_cmd_argc], token, 127);
        s_cmd_argv[s_cmd_argc][127] = 0;
        s_cmd_argc++;
        token = strtok(nullptr, " \t\r\n");
    }

    if (s_cmd_argc == 0) return;

    // Procurar comando registrado
    for (int i = 0; i < s_num_commands; i++) {
        if (strcmp(s_commands[i].name, s_cmd_argv[0]) == 0) {
            s_commands[i].function();
            return;
        }
    }

    printf("[BO1 CONSOLE] Comando desconhecido: \"%s\"\n", s_cmd_argv[0]);
}

void Cbuf_Execute(void) {
    char line[512];
    int line_idx = 0;

    int i = 0;
    while (i < s_cmd_text_len) {
        char c = s_cmd_text[i++];
        if (c == '\n' || c == ';') {
            line[line_idx] = 0;
            line_idx = 0;
            Cmd_ExecuteString(line);
        } else if (line_idx < 511) {
            line[line_idx++] = c;
        }
    }

    if (line_idx > 0) {
        line[line_idx] = 0;
        Cmd_ExecuteString(line);
    }

    s_cmd_text_len = 0;
    s_cmd_text[0] = 0;
}
