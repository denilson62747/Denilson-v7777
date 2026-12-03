#pragma once

#include "bo1_types.h"
#include "bo1_ptr32.h"
#include "bo1_memory.h"
#include "bo1_math.h"
#include "bo1_cmd.h"
#include "bo1_fastfile.h"
#include "bo1_entity.h"
#include "bo1_gamestate.h"
#include "bo1_events.h"
#include "bo1_zones.h"
#include "bo1_spawner.h"
#include "bo1_assets.h"
#include "bo1_player_weapons.h"
#include "bo1_asset_loaders.h"
#include "bo1_map_loader.h"
#include "bo1_ios_import.h"
#include "bo1_audio_vfx.h"
#include "bo1_diagnostics.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Integrated Engine Controller (Subsystem Orchestrator)
// Fase 10: Ciclo de vida iOS, descarregamento zero-leak e auditoria de estabilidade
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BO1_STATE_UNINITIALIZED = 0,
    BO1_STATE_INITIALIZING = 1,
    BO1_STATE_IDLE_MENU = 2,
    BO1_STATE_LOADING_FASTFILE = 3,
    BO1_STATE_IN_GAME = 4,
    BO1_STATE_SHUTDOWN = 5
} BO1EngineState;

typedef struct {
    BO1EngineState state;
    char current_zone[64];
    uint32_t active_assets_count;
    size_t hunk_total_mb;
    size_t hunk_used_kb;
    int frame_count;
    float current_fps;
    int developer_mode;
    int fastfiles_missing; // 1 se os FastFiles originais ainda não foram copiados pelo usuário
    int paused_by_interruption;
    uint32_t zone_load_count;
    uint32_t zone_unload_count;
} BO1EngineStatus;

// Ciclo de vida principal da Engine
int  BO1_Engine_Init(size_t arena_size_mb);
void BO1_Engine_Frame(float delta_time);
int  BO1_Engine_LoadZone(const char* zone_name);
int  BO1_Engine_LoadZoneFromFile(const char* zone_name, const char* ff_filepath);
int  BO1_Engine_UnloadZone(void);
int  BO1_Engine_StartIndependentSession(const char* map_name);
int  BO1_Engine_RestartMatch(void);
void BO1_Engine_ExecuteCommand(const char* cmd_string);
void BO1_Engine_Pause(void);
void BO1_Engine_Resume(void);
void BO1_Engine_HandleInterruption(int began);
void BO1_Engine_OnMemoryWarning(void);
void BO1_Engine_Shutdown(void);
BO1EngineStatus BO1_Engine_GetStatus(void);
BO1AssetAuditReport BO1_Engine_GetLastAssetReport(void);

// Manipulação de entrada do jogador (Touch HUD ou MFi Controller)
void BO1_Engine_HandleInput(const usercmd_s* cmd);

#ifdef __cplusplus
}
#endif
