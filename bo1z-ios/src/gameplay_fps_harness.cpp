#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "bo1_engine.h"
#include "bo1_fastfile.h"
#include "bo1_metal_pipeline.h"
#include "bo1_diagnostics.h"
#include "demo_world.h"
#include "gameplay_fps.h"

int main(int argc, char** argv) {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS: HARNESS DE GAMEPLAY FPS & ZOMBIES (FASE 5B)\n");
    printf("=================================================================\n\n");

    // 1. Inicializar Diagnósticos e Motor
    Log_Init("gameplay_fps_validation.log");
    Log_Write(LOG_LEVEL_INFO, "FPS HAWK", "Iniciando sessao de teste jogavel de FPS e Zumbis...");

    assert(BO1_Engine_Init(128) == 1);
    assert(DemoWorld_Init() == 1);
    assert(Gameplay_Init() == 1);
    assert(MetalRenderer_Init(2556, 1179) == 1);

    Log_Write(LOG_LEVEL_INFO, "FPS HAWK", "Todos os subsistemas de gameplay inicializados com sucesso.");

    // 2. Simular 300 Quadros de Partida Ativa (Ataques, Disparos, Zumbis, HUD)
    float frame_delta = 1.0f / 60.0f;
    Log_Write(LOG_LEVEL_INFO, "FPS HAWK", "Iniciando simulacao de 300 quadros de combate intensivo...");

    for (int frame = 1; frame <= 300; frame++) {
        usercmd_s cmd;
        memset(&cmd, 0, sizeof(cmd));
        cmd.serverTime = frame * 16;
        cmd.forwardmove = 127; // Jogador avançando

        int is_firing = 0;
        // Disparar a cada 30 quadros
        if (frame % 30 == 0) {
            is_firing = 1;
            Log_Write(LOG_LEVEL_INFO, "COMBAT", "Frame %3d | Jogador disparando arma contra zumbis...", frame);
        }

        // Recarregar pente no frame 150
        if (frame == 150) {
            Gameplay_ReloadWeapon();
            Log_Write(LOG_LEVEL_INFO, "COMBAT", "Frame 150 | Jogador efetuou recarga de municao.");
        }

        // Atualizar Mundo, Gameplay e Renderizador
        DemoWorld_Update(frame_delta, &cmd);
        Gameplay_Update(frame_delta, &cmd, is_firing);
        BO1_Engine_Frame(frame_delta);

        MetalRenderer_BeginFrame();
        MetalRenderer_EndFrame(frame_delta);

        // Relatório periódico de HUD e Zumbis vivos
        if (frame % 60 == 0) {
            const GameState* state = Gameplay_GetState();
            uint32_t z_count = 0;
            Gameplay_GetZombies(&z_count);

            Log_Write(LOG_LEVEL_INFO, "HUD", "Frame %3d | Onda: %d | Vida: %d/%d | Pontos: %d | Zumbis Vivos: %u | Pente: %d/%d",
                      frame, state->wave_number, state->player_health, state->player_max_health,
                      state->score, z_count, state->weapons[state->current_weapon_idx].ammo_mag,
                      state->weapons[state->current_weapon_idx].ammo_reserve);
        }
    }

    // 3. Relatório Final
    const GameState* final_state = Gameplay_GetState();
    Log_Write(LOG_LEVEL_INFO, "FPS HAWK", "================================================================");
    Log_Write(LOG_LEVEL_INFO, "FPS HAWK", "  RESULTADOS FINAIS DA DEMONSTRACAO FPS (FASE 5B)");
    Log_Write(LOG_LEVEL_INFO, "FPS HAWK", "================================================================");
    Log_Write(LOG_LEVEL_INFO, "FPS HAWK", "  * Onda Final Alcançada        : %d", final_state->wave_number);
    Log_Write(LOG_LEVEL_INFO, "FPS HAWK", "  * Pontuação Total Acumulada   : %d", final_state->score);
    Log_Write(LOG_LEVEL_INFO, "FPS HAWK", "  * Vida Restante do Jogador    : %d/%d", final_state->player_health, final_state->player_max_health);
    Log_Write(LOG_LEVEL_INFO, "FPS HAWK", "================================================================");

    assert(final_state->score > 0);

    // 4. Limpeza
    Gameplay_Shutdown();
    DemoWorld_Shutdown();
    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();
    Log_Shutdown();

    printf("=================================================================\n");
    printf("  HARNESS DE GAMEPLAY FPS & ZOMBIES (FASE 5B) EXECUTADO COM SUCESSO!\n");
    printf("=================================================================\n");
    return 0;
}
