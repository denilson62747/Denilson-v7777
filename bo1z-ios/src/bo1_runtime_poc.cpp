#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bo1_types.h"
#include "bo1_memory.h"
#include "bo1_math.h"
#include "bo1_cmd.h"

// Estados do Motor BO1 Nativo
enum EngineState {
    ENGINE_STATE_UNINITIALIZED = 0,
    ENGINE_STATE_INITIALIZING  = 1,
    ENGINE_STATE_HUNK_READY    = 2,
    ENGINE_STATE_CMD_READY     = 3,
    ENGINE_STATE_RUNNING       = 4,
    ENGINE_STATE_SHUTDOWN      = 5
};

static EngineState s_engineState = ENGINE_STATE_UNINITIALIZED;
static char s_currentMap[64] = "none";
static int s_developerMode = 0;

// Comandos de Console Nativos
static void Cmd_DevMap_f() {
    if (Cmd_Argc() < 2) {
        printf("[BO1 CONSOLE] Uso: devmap <nome_do_mapa>\n");
        return;
    }
    const char* mapname = Cmd_Argv(1);
    strncpy(s_currentMap, mapname, 63);
    s_currentMap[63] = 0;
    printf("[BO1 ENGINE] >>> Carregando Mapa (Zombies/SP): \"%s\" <<<\n", s_currentMap);
    printf("[BO1 ENGINE] FastFiles Esperados: common.ff, common_zombie.ff, %s.ff\n", s_currentMap);
}

static void Cmd_Set_f() {
    if (Cmd_Argc() < 3) {
        printf("[BO1 CONSOLE] Uso: set <dvar> <valor>\n");
        return;
    }
    const char* dvar = Cmd_Argv(1);
    const char* val = Cmd_Argv(2);
    if (strcmp(dvar, "developer") == 0) {
        s_developerMode = atoi(val);
        printf("[BO1 DVAR] developer = %d\n", s_developerMode);
    } else {
        printf("[BO1 DVAR] %s = \"%s\"\n", dvar, val);
    }
}

static void Cmd_Version_f() {
    printf("[BO1 VERSION] Call of Duty: Black Ops 1 (KisakBlack ARM64 Native PoC v1.0.0-iOS)\n");
    printf("[BO1 VERSION] Target: arm64-apple-ios / A16 Bionic Ready\n");
    printf("[BO1 VERSION] ABI: LP64 com Emulacao ArenaPtr 32-bit Wire-Compatible\n");
}

static void Cmd_MemInfo_f() {
    hunkUsed_t stats;
    size_t total;
    Hunk_GetStats(&stats, &total);
    printf("[BO1 MEMINFO] Hunk Total: %zu MB | Permanente: %d KB | Temp: %d KB\n",
           total / (1024 * 1024), stats.permanent / 1024, stats.temp / 1024);
}

int main(int argc, char** argv) {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS — PROVA DE CONCEITO DE RUNTIME NATIVO ARM64\n");
    printf("=================================================================\n\n");

    s_engineState = ENGINE_STATE_INITIALIZING;
    printf("[1] Inicializando Subsistema de Memoria Hunk (128 MB Arena):\n");
    if (!Hunk_Init(128 * 1024 * 1024)) {
        fprintf(stderr, "[ERRO FATAL] Falha na inicializacao do Hunk Allocator.\n");
        return 1;
    }
    s_engineState = ENGINE_STATE_HUNK_READY;
    printf("  * Hunk Allocator: PRONTO (Base = %p)\n\n", (void*)g_engineArenaBase);

    printf("[2] Inicializando Subsistema de Comandos e Console:\n");
    Cmd_Init();
    Cmd_AddCommand("devmap", Cmd_DevMap_f);
    Cmd_AddCommand("set", Cmd_Set_f);
    Cmd_AddCommand("version", Cmd_Version_f);
    Cmd_AddCommand("meminfo", Cmd_MemInfo_f);
    s_engineState = ENGINE_STATE_CMD_READY;
    printf("  * Comandos Registrados: devmap, set, version, meminfo\n\n");

    printf("[3] Executando Script de Inicializacao do Motor:\n");
    printf("-----------------------------------------------------------------\n");
    Cbuf_AddText("version\n");
    Cbuf_AddText("set developer 1\n");
    Cbuf_AddText("set fs_game \"mods/bo1z\"\n");
    Cbuf_AddText("meminfo\n");
    Cbuf_AddText("devmap zombie_theater\n");
    Cbuf_Execute();
    printf("-----------------------------------------------------------------\n\n");

    printf("[4] Executando Teste de Matematica Vetorial e Matrizes (Treyarch Math):\n");
    vec3_t origin = { 120.0f, -450.0f, 64.0f };
    vec3_t direction = { 1.0f, 0.5f, 0.0f };
    float len = VectorNormalize(direction);
    printf("  * VectorNormalize(direction) -> Comprimento Original: %.3f, Normalizado: (%.3f, %.3f, %.3f)\n",
           len, direction[0], direction[1], direction[2]);

    vec3_t player_angles = { 15.0f, 90.0f, 0.0f }; // pitch 15, yaw 90, roll 0
    vec3_t axis[3];
    AnglesToAxis(player_angles, axis);
    printf("  * AnglesToAxis (Pitch=15, Yaw=90) -> Forward Vector: (%.3f, %.3f, %.3f)\n",
           axis[0][0], axis[0][1], axis[0][2]);

    cplane_s test_plane;
    VectorCopy(axis[0], test_plane.normal);
    test_plane.dist = DotProduct(origin, test_plane.normal);
    test_plane.type = 3;
    printf("  * Plano de Colisao Gerado: Distancia = %.2f, Normal = (%.2f, %.2f, %.2f)\n\n",
           test_plane.dist, test_plane.normal[0], test_plane.normal[1], test_plane.normal[2]);

    s_engineState = ENGINE_STATE_RUNNING;
    printf("[5] Status do Runtime Nativo:\n");
    printf("  * Estado Atual: %s\n", s_engineState == ENGINE_STATE_RUNNING ? "ENGINE_STATE_RUNNING" : "ERRO");
    printf("  * Mapa Ativo   : %s\n", s_currentMap);
    printf("  * Developer    : %d\n\n", s_developerMode);

    // Finalizar
    Hunk_Shutdown();
    s_engineState = ENGINE_STATE_SHUTDOWN;

    printf("=================================================================\n");
    printf("  PROVA DE CONCEITO DO RUNTIME CONCLUIDA COM SUCESSO NO ARM64!\n");
    printf("=================================================================\n");
    return 0;
}
