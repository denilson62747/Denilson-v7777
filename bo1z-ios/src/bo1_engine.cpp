#include "bo1_engine.h"
#include "bo1_metal_pipeline.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static BO1EngineStatus s_status;
static playerState_s s_localPlayerState;
static BO1AssetAuditReport s_lastAssetReport;
static int s_serverTimeMs = 0;
static usercmd_s s_pendingCmd;
static int s_hasPendingCmd = 0;

static size_t   s_hunkEngineMark = 16;
static size_t   s_hunkMatchMark = 16;
static uint32_t s_savedRefCount = 0;
static int      s_hasLoadedZone = 0;
static int      s_interruptedByOS = 0;

static void EngineCmd_Devmap_f(void) {
    if (Cmd_Argc() < 2) {
        printf("[BO1] Uso: devmap <mapname>\n");
        return;
    }
    BO1_Engine_LoadZone(Cmd_Argv(1));
}

static void EngineCmd_Fastfile_f(void) {
    if (Cmd_Argc() < 2) {
        printf("[BO1] FastFile atual: %s (Total assets: %u)\n",
               s_status.current_zone, s_status.active_assets_count);
        return;
    }
    const char* ff_path = Cmd_Argv(1);
    FastFileStatus ff_stat;
    if (DB_LoadFastFile(ff_path, &ff_stat)) {
        s_status.active_assets_count = DB_GetAssetCount();
        strncpy(s_status.current_zone, ff_path, 63);
        s_status.fastfiles_missing = 0;
    } else {
        s_status.fastfiles_missing = 1;
    }
}

static void EngineCmd_Status_f(void) {
    hunkUsed_t hunk;
    size_t total;
    Hunk_GetStats(&hunk, &total);
    BO1GameSessionState gs = GS_GetSession();
    BO1EntityStats est = G_GetEntityStats();
    BO1MapStatus mstat = MapLoader_GetStatus();
    BO1AudioVFXStatus avx = AudioVFX_GetStatus();

    printf("=================================================================\n");
    printf("  STATUS DO MOTOR BO1 ZOMBIES (ARM64 iOS - FASE 10)\n");
    printf("=================================================================\n");
    printf("  * Estado Engine / GS  : %d / %s (Round %d)\n",
           s_status.state, GS_StateName(gs.current_state), gs.current_round);
    printf("  * Mapa / Zona         : %s (MapLoader=%s, Brushes=%u, MapEnts=%s)\n",
           s_status.current_zone, mstat.loaded ? "OK" : "Fallback", mstat.brush_count,
           mstat.has_map_ents ? "SIM" : "NAO");
    printf("  * Assets / Tex / Mod  : %u assets | %u texturas | %u materiais | %u modelos\n",
           s_status.active_assets_count, Tex_GetCount(), Mat_GetCount(), Model_GetCount());
    printf("  * Entidades / Zumbis  : %u ativas / %u zumbis (ArenaPtr invalid=%u)\n",
           est.active_count, est.zombie_count, ArenaPtr_GetInvalidCount());
    printf("  * Audio / VFX         : %u eventos som | %u particulas (%u ativas)\n",
           avx.audio_events_emitted, avx.vfx_spawned, avx.active_particles);
    printf("  * Hunk Total / Usado  : %zu MB / %d KB (Integridade=%s)\n",
           total / (1024 * 1024), hunk.permanent / 1024,
           Hunk_ValidateIntegrity(nullptr) ? "OK" : "ERRO");
    printf("  * Zonas Loads/Unloads : %u / %u\n",
           s_status.zone_load_count, s_status.zone_unload_count);
    printf("  * Quadros Renderizados: %d (FPS: %.1f)\n", s_status.frame_count, s_status.current_fps);
    printf("  * FastFiles Reais     : %s\n", s_status.fastfiles_missing ? "Aguardando instalacao do usuario" : "Carregados");
    printf("=================================================================\n");
}

int BO1_Engine_Init(size_t arena_size_mb) {
    memset(&s_status, 0, sizeof(s_status));
    memset((void*)&s_localPlayerState, 0, sizeof(s_localPlayerState));
    memset(&s_lastAssetReport, 0, sizeof(s_lastAssetReport));
    memset((void*)&s_pendingCmd, 0, sizeof(s_pendingCmd));
    s_serverTimeMs = 0;
    s_hasPendingCmd = 0;
    s_hunkEngineMark = 16;
    s_hunkMatchMark = 16;
    s_savedRefCount = 0;
    s_hasLoadedZone = 0;
    s_interruptedByOS = 0;

    s_status.state = BO1_STATE_INITIALIZING;
    strncpy(s_status.current_zone, "none", 63);
    s_status.fastfiles_missing = 1;
    s_status.current_fps = 0.0f;

    size_t bytes = (arena_size_mb == 0 ? 128 : arena_size_mb) * 1024 * 1024;
    s_status.hunk_total_mb = bytes / (1024 * 1024);

    if (!Hunk_Init(bytes)) {
        fprintf(stderr, "[BO1 ENGINE] Falha na inicializacao do subsistema de memoria.\n");
        s_status.state = BO1_STATE_UNINITIALIZED;
        return 0;
    }

    Cmd_Init();
    Evt_Init();
    GS_Init();

    Cmd_AddCommand("devmap", EngineCmd_Devmap_f);
    Cmd_AddCommand("fastfile", EngineCmd_Fastfile_f);
    Cmd_AddCommand("status", EngineCmd_Status_f);
    BO1_Commands_RegisterPhase7();

    DB_Init();
    Assets_Init();
    AssetLoaders_Init();
    MapLoader_Init();

    if (!G_InitEntities()) {
        fprintf(stderr, "[BO1 ENGINE] Falha ao inicializar pool de entidades no Hunk.\n");
        Hunk_Shutdown();
        s_status.state = BO1_STATE_UNINITIALIZED;
        return 0;
    }

    // Marca base do Hunk: tudo alocado apos este ponto pertence a zonas/mapas/entidades e sera reciclado em UnloadZone
    s_hunkEngineMark = Hunk_GetLowMark();
    s_hunkMatchMark = s_hunkEngineMark;

    Zone_Init();
    Spawner_Init();
    PW_Init();
    AudioVFX_Init();
    Log_Init(nullptr);

    GS_SetState(GS_FRONTEND_MENU, "engine_initialized");
    Evt_DispatchAll();

    s_status.state = BO1_STATE_IDLE_MENU;
    printf("[BO1 ENGINE] Motor integrado (Fase 10) inicializado com sucesso (Estado: IDLE_MENU, BaseMark=%zu).\n",
           s_hunkEngineMark);
    return 1;
}

static void HydrateLoadedAssetsAndMap(const char* zone_name) {
    Model_LoadFromAsset("xmodel/zombie_walker_synth");
    Model_LoadFromAsset("xmodel/supply_crate_synth");
    Model_LoadFromAsset("xmodel/perk_machine_synth");
    Model_LoadFromAsset("xmodel/door_barricade_synth");
    Model_LoadFromAsset("xmodel/weapon_viewmodel_synth");
    Mat_LoadFromAsset("mc/mtl_zombie_prototype");
    MapLoader_LoadFromDB(zone_name);
}

static void StartGameplaySessionForZone(const char* zone_name) {
    GS_SetActiveMap(zone_name);
    Zone_LoadMapLayout(zone_name);

    BO1MapStatus mstat = MapLoader_GetStatus();
    float spawn_pos[3] = { 0.0f, 0.0f, 0.0f };
    if (mstat.loaded) {
        VectorCopy(mstat.spawn_origin, spawn_pos);
    }
    PW_SpawnPlayer(spawn_pos);
    Spawner_BeginRound(1);
    GS_StartRound(1);

    // Revalidar grafo completo de referências cruzadas após hidratação de mapa/modelos/materiais/entidades
    s_lastAssetReport = Assets_AuditCurrent(zone_name);
    Evt_DispatchAll();
}

int BO1_Engine_UnloadZone(void) {
    if (s_status.state == BO1_STATE_UNINITIALIZED || s_status.state == BO1_STATE_SHUTDOWN) {
        return 0;
    }

    GS_SetState(GS_FRONTEND_MENU, "zone_unload");
    Evt_DispatchAll();

    PW_Shutdown();
    Spawner_Shutdown();
    Zone_Shutdown();
    G_ResetEntitiesForZoneUnload();
    MapLoader_Reset();
    AssetLoaders_Reset();
    MetalRenderer_ClearTextures();
    DB_UnloadFastFile(nullptr);

    // Reivindicar 100% das alocacoes de FastFile/Map/Entidades na Arena Hunk
    Hunk_ClearToLowMark(s_hunkEngineMark);
    s_hunkMatchMark = s_hunkEngineMark;
    s_savedRefCount = 0;

    Zone_Init();
    Spawner_Init();
    PW_Init();

    strncpy(s_status.current_zone, "none", 63);
    s_status.active_assets_count = 0;
    s_hasPendingCmd = 0;
    s_interruptedByOS = 0;
    s_status.paused_by_interruption = 0;

    if (s_hasLoadedZone) {
        s_status.zone_unload_count++;
        s_hasLoadedZone = 0;
    }

    s_status.state = BO1_STATE_IDLE_MENU;
    hunkUsed_t hunk;
    size_t total = 0;
    Hunk_GetStats(&hunk, &total);
    s_status.hunk_used_kb = (size_t)(hunk.permanent / 1024);
    return 1;
}

int BO1_Engine_LoadZoneFromFile(const char* zone_name, const char* ff_filepath) {
    if (!zone_name || !zone_name[0]) return 0;

    if (s_hasLoadedZone) {
        BO1_Engine_UnloadZone();
    }

    s_status.state = BO1_STATE_LOADING_FASTFILE;
    GS_SetState(GS_LOADING_ZONE, zone_name);
    printf("[BO1 ENGINE] Iniciando carregamento da Zona / Mapa: \"%s\" (%s)...\n",
           zone_name, ff_filepath ? ff_filepath : "sem_arquivo");

    s_lastAssetReport = Assets_LoadAndAuditZone(zone_name, ff_filepath);
    uint32_t asset_count = DB_GetAssetCount();

    if (asset_count > 0 && s_lastAssetReport.ready_for_gameplay) {
        strncpy(s_status.current_zone, zone_name, 63);
        s_status.active_assets_count = asset_count;
        s_status.fastfiles_missing = 0;
        s_hasLoadedZone = 1;
        s_status.zone_load_count++;

        HydrateLoadedAssetsAndMap(zone_name);
        s_hunkMatchMark = Hunk_GetLowMark();
        s_savedRefCount = DB_GetRefCount();

        StartGameplaySessionForZone(zone_name);
        s_status.state = BO1_STATE_IN_GAME;
        printf("[BO1 ENGINE] Mapa \"%s\" carregado e em execucao!\n", zone_name);
        return 1;
    } else {
        BO1_Engine_UnloadZone();
        strncpy(s_status.current_zone, zone_name, 63);
        s_status.state = BO1_STATE_IDLE_MENU;
        s_status.fastfiles_missing = 1;
        GS_SetState(GS_FRONTEND_MENU, "fastfile_missing");
        Evt_DispatchAll();
        printf("[BO1 ENGINE] Zona \"%s\" nao carregada. O app aguarda os arquivos copiados pelo usuario.\n", zone_name);
        return 0;
    }
}

int BO1_Engine_LoadZone(const char* zone_name) {
    if (!zone_name || !zone_name[0]) return 0;
    char zone_dir[320];
    Import_GetZoneDirectory(zone_dir, sizeof(zone_dir));
    char filepath[512];
    snprintf(filepath, sizeof(filepath), "%s/%s.ff", zone_dir, zone_name);
    return BO1_Engine_LoadZoneFromFile(zone_name, filepath);
}

int BO1_Engine_StartIndependentSession(const char* map_name) {
    const char* name = (map_name && map_name[0]) ? map_name : "bunker51_independent";
    const char* tmpdir = getenv("TMPDIR");
    if (!tmpdir || !tmpdir[0]) tmpdir = "/tmp";

    char tmp_ff[512];
    snprintf(tmp_ff, sizeof(tmp_ff), "%s/bo1_independent_%s.ff", tmpdir, name);
    if (DB_CreateSyntheticMapFastFile(tmp_ff, name, 1)) {
        int ok = BO1_Engine_LoadZoneFromFile(name, tmp_ff);
        remove(tmp_ff);
        if (ok) {
            // Manter indicador de ausência de FastFiles comerciais reais
            s_status.fastfiles_missing = 1;
            return 1;
        }
    }

    if (s_hasLoadedZone) {
        BO1_Engine_UnloadZone();
    }
    strncpy(s_status.current_zone, name, 63);
    s_hasLoadedZone = 1;
    s_status.zone_load_count++;
    HydrateLoadedAssetsAndMap(name);
    s_hunkMatchMark = Hunk_GetLowMark();
    s_savedRefCount = DB_GetRefCount();
    StartGameplaySessionForZone(name);
    s_status.state = BO1_STATE_IN_GAME;
    return 1;
}

int BO1_Engine_RestartMatch(void) {
    if (s_status.state == BO1_STATE_UNINITIALIZED || s_status.state == BO1_STATE_SHUTDOWN) return 0;
    char zone_copy[64];
    strncpy(zone_copy, s_status.current_zone, 63);
    zone_copy[63] = '\0';
    if (strcmp(zone_copy, "none") == 0) strncpy(zone_copy, "bunker51_independent", 63);

    GS_SetState(GS_LOADING_ZONE, "match_restart");
    Evt_DispatchAll();

    PW_Shutdown();
    Spawner_Shutdown();
    Zone_Shutdown();
    G_ResetEntitiesForZoneUnload();
    DB_TruncateRefs(s_savedRefCount);
    Hunk_ClearToLowMark(s_hunkMatchMark);

    Zone_Init();
    Spawner_Init();
    PW_Init();

    s_interruptedByOS = 0;
    s_status.paused_by_interruption = 0;
    StartGameplaySessionForZone(zone_copy);
    s_status.state = BO1_STATE_IN_GAME;
    return 1;
}

void BO1_Engine_Frame(float delta_time) {
    if (s_status.state == BO1_STATE_UNINITIALIZED || s_status.state == BO1_STATE_SHUTDOWN) {
        return;
    }

    if (delta_time < 0.0f) delta_time = 0.0f;
    if (delta_time > 0.1f) delta_time = 0.1f;

    if (delta_time > 0.0f) {
        s_serverTimeMs += (int)(delta_time * 1000.0f);
    }

    Cbuf_Execute();
    GS_Update(delta_time);
    BO1GameSessionState gs = GS_GetSession();

    int is_moving = 0;
    if (gs.current_state == GS_PLAYING) {
        const usercmd_s* cmd_ptr = s_hasPendingCmd ? &s_pendingCmd : nullptr;
        if (cmd_ptr && (cmd_ptr->forwardmove != 0 || cmd_ptr->rightmove != 0)) {
            is_moving = 1;
        }
        PW_ApplyInput(cmd_ptr, delta_time);
        s_hasPendingCmd = 0;

        Spawner_Update(delta_time, PW_GetPlayerEntity());
        G_RunEntities(delta_time, s_serverTimeMs);
    } else {
        s_hasPendingCmd = 0;
    }

    Evt_DispatchAll();
    AudioVFX_Update(delta_time, is_moving);
    Telemetry_Update(delta_time);

    s_status.frame_count++;
    if (delta_time > 0.0001f) {
        s_status.current_fps = 1.0f / delta_time;
    }

    hunkUsed_t hunk;
    size_t total;
    Hunk_GetStats(&hunk, &total);
    s_status.hunk_used_kb = (size_t)(hunk.permanent / 1024);
}

void BO1_Engine_ExecuteCommand(const char* cmd_string) {
    if (!cmd_string) return;
    Cbuf_AddText(cmd_string);
    Cbuf_AddText("\n");
    Cbuf_Execute();
    Evt_DispatchAll();
}

void BO1_Engine_Pause(void) {
    s_interruptedByOS = 0;
    s_status.paused_by_interruption = 0;
    GS_Pause();
    Evt_DispatchAll();
}

void BO1_Engine_Resume(void) {
    s_interruptedByOS = 0;
    s_status.paused_by_interruption = 0;
    GS_Resume();
    Evt_DispatchAll();
}

void BO1_Engine_HandleInterruption(int began) {
    if (s_status.state == BO1_STATE_UNINITIALIZED || s_status.state == BO1_STATE_SHUTDOWN) return;
    BO1GameSessionState gs = GS_GetSession();
    if (began) {
        if (gs.current_state == GS_PLAYING ||
            gs.current_state == GS_ROUND_INTERMISSION ||
            gs.current_state == GS_COUNTDOWN) {
            if (GS_SetState(GS_PAUSED, "os_interruption")) {
                s_interruptedByOS = 1;
                s_status.paused_by_interruption = 1;
            }
        }
        s_hasPendingCmd = 0;
        Evt_DispatchAll();
        Log_Write(LOG_LEVEL_INFO, "LIFECYCLE", "Interrupcao do sistema recebida (AutoPause=%d)", s_interruptedByOS);
    } else {
        if (s_interruptedByOS && gs.current_state == GS_PAUSED) {
            BO1GameStateId target = (gs.previous_state == GS_ROUND_INTERMISSION)
                                        ? GS_ROUND_INTERMISSION
                                        : GS_PLAYING;
            GS_SetState(target, "os_resume");
        }
        s_interruptedByOS = 0;
        s_status.paused_by_interruption = 0;
        Evt_DispatchAll();
        Log_Write(LOG_LEVEL_INFO, "LIFECYCLE", "Retomada do sistema concluida");
    }
}

void BO1_Engine_OnMemoryWarning(void) {
    if (s_status.state == BO1_STATE_UNINITIALIZED || s_status.state == BO1_STATE_SHUTDOWN) return;
    Evt_DispatchAll();
    uint32_t hunk_blocks = 0;
    int hunk_ok = Hunk_ValidateIntegrity(&hunk_blocks);
    uint32_t invalid_refs = G_ValidateArenaReferences();
    Log_Write(LOG_LEVEL_WARNING, "MEMORY",
              "Aviso de memoria iOS: HunkIntegro=%d (blocos=%u), RefsInvalidas=%u",
              hunk_ok, hunk_blocks, invalid_refs);
}

void BO1_Engine_HandleInput(const usercmd_s* cmd) {
    if (!cmd) return;
    s_localPlayerState.commandTime = cmd->serverTime;
    s_localPlayerState.delta_angles[0] = (float)cmd->angles[0] * (360.0f / 65536.0f);
    s_localPlayerState.delta_angles[1] = (float)cmd->angles[1] * (360.0f / 65536.0f);
    s_localPlayerState.delta_angles[2] = (float)cmd->angles[2] * (360.0f / 65536.0f);

    if (cmd->forwardmove != 0 || cmd->rightmove != 0) {
        s_localPlayerState.speed = 190.0f;
    } else {
        s_localPlayerState.speed = 0.0f;
    }

    s_pendingCmd = *cmd;
    s_hasPendingCmd = 1;
}

void BO1_Engine_Shutdown(void) {
    if (s_status.state == BO1_STATE_UNINITIALIZED || s_status.state == BO1_STATE_SHUTDOWN) {
        return;
    }
    printf("[BO1 ENGINE] Encerrando motor e liberando todos os subsistemas...\n");
    AudioVFX_Shutdown();
    PW_Shutdown();
    Spawner_Shutdown();
    Zone_Shutdown();
    G_ShutdownEntities();
    MapLoader_Shutdown();
    AssetLoaders_Shutdown();
    Assets_Shutdown();
    GS_Shutdown();
    Evt_DispatchAll();
    Evt_Shutdown();
    DB_Shutdown();
    Log_Shutdown();
    Hunk_Shutdown();
    s_hasLoadedZone = 0;
    s_interruptedByOS = 0;
    s_status.state = BO1_STATE_SHUTDOWN;
    printf("[BO1 ENGINE] Motor encerrado com sucesso.\n");
}

BO1EngineStatus BO1_Engine_GetStatus(void) {
    return s_status;
}

BO1AssetAuditReport BO1_Engine_GetLastAssetReport(void) {
    return s_lastAssetReport;
}
