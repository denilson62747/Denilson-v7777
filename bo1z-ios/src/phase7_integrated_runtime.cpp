#include <stdio.h>
#include <string.h>
#undef NDEBUG
#include <assert.h>
#include "bo1_engine.h"
#include "bo1_metal_pipeline.h"
#include "bo1_diagnostics.h"
#include "xcode_gen.h"

static uint32_t g_observedEvents = 0;

static void RuntimeEventObserver(const BO1Event* evt, void* user_data) {
    (void)user_data;
    g_observedEvents++;
    if (evt->type == EVT_DOOR_OPENED || evt->type == EVT_ZONE_UNLOCKED ||
        evt->type == EVT_ROUND_STARTED || evt->type == EVT_GAME_STATE_CHANGED) {
        printf("  [EVT #%u] %-20s | ent=%d arg0=%d arg1=%d text=\"%s\"\n",
               evt->sequence_id, Evt_TypeName(evt->type),
               evt->entity_id, evt->arg0, evt->arg1, evt->text);
    }
}

int main() {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS - FASE 7: RUNTIME INTEGRADO DO MOTOR\n");
    printf("=================================================================\n\n");

    Log_Init("phase7_runtime.log");
    assert(XcodeGen_GenerateProject() == 1);

    printf("[1] Inicializando subsistemas integrados (Arena Hunk 64 MB)...\n");
    assert(BO1_Engine_Init(64) == 1);
    assert(MetalRenderer_Init(2556, 1179) == 1);
    Evt_Subscribe(EVT_NONE, RuntimeEventObserver, nullptr);

    printf("\n[2] Criando e carregando FastFile sintetico independente...\n");
    const char* synth_ff = "phase7_bunker51.ff";
    assert(DB_CreateSyntheticFastFile(synth_ff, "bunker51") == 1);
    assert(BO1_Engine_LoadZoneFromFile("bunker51", synth_ff) == 1);

    BO1AssetAuditReport audit = BO1_Engine_GetLastAssetReport();
    printf("  * Auditoria de Assets: %u/%u resolvidos (Ready=%d)\n",
           audit.resolved_count, audit.total_dependencies, audit.ready_for_gameplay);

    printf("\n[3] Simulando ciclo integrado de combate, comandos, portas e Metal 3...\n");
    BO1_Engine_ExecuteCommand("give_points 1200");
    BO1_Engine_ExecuteCommand("open_door door_east_wing");
    BO1_Engine_ExecuteCommand("spawn_zombie 1");

    // Posicionar um zumbi na linha de mira para validar disparo real do jogador
    gentity_s* target = Spawner_ForceSpawnZombie(0);
    assert(target != nullptr);
    target->origin[0] = 220.0f;
    target->origin[1] = 0.0f;
    target->origin[2] = 0.0f;
    target->health = 120;
    target->ai_state = ZAI_CHASE_PLAYER;

    // Simular 60 quadros com disparo, movimentação, pause/resume e submissão Metal 3
    for (int f = 1; f <= 60; f++) {
        if (f == 10) {
            usercmd_s cmd;
            memset(&cmd, 0, sizeof(cmd));
            cmd.serverTime = f * 16;
            cmd.buttons = BTN_SWITCH_WPN; // Troca para MP40-Proto
            BO1_Engine_HandleInput(&cmd);
        } else if (f == 15 || f == 22) {
            usercmd_s cmd;
            memset(&cmd, 0, sizeof(cmd));
            cmd.serverTime = f * 16;
            cmd.buttons = BTN_ATTACK;
            BO1_Engine_HandleInput(&cmd);
        } else if (f == 30) {
            BO1_Engine_Pause();
            assert(GS_GetSession().current_state == GS_PAUSED);
        } else if (f == 35) {
            BO1_Engine_Resume();
            assert(GS_GetSession().current_state == GS_PLAYING);
        }

        BO1_Engine_Frame(1.0f / 60.0f);

        MetalRenderer_BeginFrame();
        MetalRenderScene_SubmitWorld();
        MetalRenderer_EndFrame(1.0f / 60.0f);
        Telemetry_Update(1.0f / 60.0f);
    }

    BO1_Engine_ExecuteCommand("status");
    BO1_Engine_ExecuteCommand("list_zones");
    BO1_Engine_ExecuteCommand("list_entities");
    BO1_Engine_ExecuteCommand("asset_audit");

    BO1PlayerHUDState hud = PW_GetHUDState();
    MetalRendererStats gpu = MetalRenderer_GetStats();
    BO1EntityStats est = G_GetEntityStats();
    BO1GameSessionState gs = GS_GetSession();

    printf("\n[4] Resumo Final do Runtime Integrado (Fase 7):\n");
    printf("  * Estado do Jogo    : %s (Round %d)\n", GS_StateName(gs.current_state), gs.current_round);
    printf("  * Zonas Ativas      : %u / %u\n", Zone_GetActiveCount(), Zone_GetCount());
    printf("  * Entidades Ativas  : %u (Players=%u, Zumbis=%u)\n", est.active_count, est.player_count, est.zombie_count);
    printf("  * HUD Jogador       : %s | Municao=%d/%d | Kills=%d | Pontos=%d\n",
           hud.active_weapon_name, hud.clip_ammo, hud.reserve_ammo, hud.kills, hud.score);
    printf("  * Eventos Bus       : %u despachados\n", g_observedEvents);
    printf("  * Metal 3 Submit    : %u entidades, %u draw calls, %u triangulos\n",
           gpu.entities_submitted, gpu.total_draw_calls, gpu.total_triangles);

    assert(Zone_GetActiveCount() == 2);
    assert(hud.kills >= 1);
    assert(gpu.entities_submitted >= 4);
    assert(g_observedEvents > 0);

    remove(synth_ff);
    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();
    Log_Shutdown();

    printf("\n=================================================================\n");
    printf("  RUNTIME INTEGRADO DA FASE 7 CONCLUIDO COM SUCESSO!\n");
    printf("=================================================================\n");
    return 0;
}
