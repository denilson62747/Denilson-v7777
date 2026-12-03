#include <stdio.h>
#include <string.h>
#include <math.h>
#include "bo1_engine.h"
#include "bo1_metal_pipeline.h"

int main() {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS — Fase 9: Demo FPS Jogavel (Bunker 51)\n");
    printf("=================================================================\n");

    if (!BO1_Engine_Init(64)) {
        fprintf(stderr, "Falha ao inicializar BO1 Engine.\n");
        return 1;
    }
    MetalRenderer_Init(2556, 1179);

    if (!BO1_Engine_StartIndependentSession("bunker51_demo")) {
        fprintf(stderr, "Falha ao iniciar sessao independente.\n");
        return 1;
    }

    BO1MapStatus mstat = MapLoader_GetStatus();
    printf("[DEMO] Mapa carregado: %s | Brushes=%u | Zonas=%u | Portas=%u | Spawners=%u | Props=%u\n",
           mstat.map_name, mstat.brush_count, mstat.ents_zone_count,
           mstat.ents_door_count, mstat.ents_spawner_count, mstat.ents_prop_count);

    gentity_s* player = PW_GetPlayerEntity();
    if (!player) return 1;

    // 1. Simular movimentação inicial + disparo contra ondas da Fase 1 até Round 2
    int audio_drained = 0;
    const float dt = 1.0f / 60.0f;

    for (int frame = 0; frame < 1200; frame++) {
        usercmd_s cmd;
        memset(&cmd, 0, sizeof(cmd));
        cmd.serverTime = frame * 16;

        // Mirar no zumbi vivo mais próximo e disparar (ou recarregar)
        if (PW_GetHUDState().clip_ammo == 0 && !PW_GetHUDState().is_reloading) {
            cmd.buttons |= BTN_RELOAD;
        }
        gentity_s* nearest_z = G_FindNearestByType(ET_ZOMBIE, player->origin, 2500.0f);
        if (nearest_z && !(nearest_z->flags & ENT_FLAG_DEAD)) {
            float dx = nearest_z->origin[0] - player->origin[0];
            float dy = nearest_z->origin[1] - player->origin[1];
            float yaw_deg = atan2f(dy, dx) * (180.0f / 3.14159265f);
            cmd.angles[1] = (int32_t)(yaw_deg * (65536.0f / 360.0f));
            cmd.buttons |= BTN_ATTACK;
        }
        if (frame < 40) cmd.forwardmove = 80;

        BO1_Engine_HandleInput(&cmd);
        BO1_Engine_Frame(dt);

        BO1AudioEvent aevt;
        while (AudioVFX_PollAudioEvent(&aevt)) {
            audio_drained++;
        }

        MetalRenderer_BeginFrame();
        MetalRenderScene_SubmitWorld();
        MetalUniforms u;
        MetalRenderer_BuildUniformsForPlayer(&u);
        MetalRenderer_EndFrame(dt);

        if (GS_GetSession().current_round >= 2) {
            break;
        }
    }

    // 2. Comprar arma na parede e abrir ala leste com pontos acumulados
    if (player->client != nullptr) {
        player->client->score += 2000;
        player->client->total_score += 2000;
    }
    GS_AddScore(2000);
    player->origin[0] = 200.0f;
    player->origin[1] = 250.0f;
    PW_TryInteractNearest();

    player->origin[0] = 590.0f;
    player->origin[1] = 0.0f;
    PW_TryInteractNearest();

    BO1PlayerHUDState hud = PW_GetHUDState();
    MetalRendererStats mstats = MetalRenderer_GetStats();
    BO1AudioVFXStatus avx = AudioVFX_GetStatus();

    printf("[DEMO] Estado Atual: Round=%d | Kills=%d | Pontos=%d | Arma=%s (%d/%d) | EastWing=%s\n",
           hud.current_round, hud.kills, hud.score, hud.active_weapon_name,
           hud.clip_ammo, hud.reserve_ammo,
           Zone_IsActive(1) ? "ABERTA" : "FECHADA");
    printf("[DEMO] Metal 3: DrawCalls=%u | Triangulos=%u | Brushes=%u | XModels=%u | AudioEvts=%d | VFX=%u\n",
           mstats.total_draw_calls, mstats.total_triangles,
           mstats.map_brushes_submitted, mstats.models_submitted,
           audio_drained, avx.vfx_spawned);

    // 3. Validar fluxo Game Over -> Restart
    G_Damage(player, player, 1000, 0);
    BO1_Engine_Frame(dt);
    printf("[DEMO] Pos-dano fatal: GameOver=%d | Reiniciando partida...\n", PW_GetHUDState().game_over);
    BO1_Engine_RestartMatch();
    printf("[DEMO] Pos-restart: Round=%d | HP=%d/%d | GameOver=%d\n",
           PW_GetHUDState().current_round, PW_GetHUDState().health,
           PW_GetHUDState().max_health, PW_GetHUDState().game_over);

    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();
    printf("[DEMO] Sessao finalizada de forma limpa.\n");
    return 0;
}
