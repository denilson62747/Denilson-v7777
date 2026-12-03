#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "bo1_engine.h"
#include "bo1_fastfile.h"
#include "bo1_metal_pipeline.h"
#include "bo1_diagnostics.h"
#include "demo_world.h"

int main(int argc, char** argv) {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS: DEMONSTRACAO 3D INDEPENDENTE (FASE 5A)\n");
    printf("=================================================================\n\n");

    // 1. Inicializar Log e Diagnósticos
    Log_Init("demo_3d_independence.log");
    Log_Write(LOG_LEVEL_INFO, "DEMO 3D", "Iniciando ambiente de testes independente 3D...");

    // 2. Inicializar Motor BO1 Zombies (128 MB Arena Hunk)
    assert(BO1_Engine_Init(128) == 1);
    Log_Write(LOG_LEVEL_INFO, "DEMO 3D", "Motor e Hunk Allocator inicializados.");

    // 3. Gerar e Carregar FastFile Sintético do Mapa Demo ("Bunker 51")
    system("mkdir -p zone");
    const char* demo_ff_path = "zone/bunker51.ff";
    assert(DemoWorld_GenerateDemoFastFile(demo_ff_path) == 1);

    FastFileStatus ff_stat;
    assert(DB_LoadFastFile(demo_ff_path, &ff_stat) == 1);
    Log_Write(LOG_LEVEL_INFO, "DEMO 3D", "FastFile do mapa independente carregado: %u assets no Hunk.", ff_stat.asset_count);

    // 4. Inicializar Mundo 3D e Câmera em Primeira Pessoa
    assert(DemoWorld_Init() == 1);
    FirstPersonCamera* cam = DemoWorld_GetCamera();
    Log_Write(LOG_LEVEL_INFO, "DEMO 3D", "camera 1P inicializada em (%.1f, %.1f, %.1f), Yaw: %.1f",
              cam->position.x, cam->position.y, cam->position.z, cam->yaw);

    // 5. Inicializar Renderizador Metal 3 (2556x1179)
    assert(MetalRenderer_Init(2556, 1179) == 1);
    Log_Write(LOG_LEVEL_INFO, "DEMO 3D", "Renderizador Metal 3 ativo: %s", MetalRenderer_GetStats().active_backend);

    // 6. Simular 180 Quadros de Gameplay em Primeira Pessoa com Movimentação e Colisões
    Log_Write(LOG_LEVEL_INFO, "DEMO 3D", "Executando simulacao de 180 quadros de gameplay (Câmera + Física + Render)...");
    float frame_delta = 1.0f / 60.0f;

    MetalVertex3D bunker_floor[6] = {
        { { -500.0f, -500.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f }, 0xFF444444 },
        { { -500.0f,  500.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f }, 0xFF444444 },
        { {  500.0f,  500.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f }, 0xFF444444 },
        { { -500.0f, -500.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f }, 0xFF444444 },
        { {  500.0f,  500.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f }, 0xFF444444 },
        { {  500.0f, -500.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f }, 0xFF444444 }
    };
    uint16_t floor_indices[6] = { 0, 1, 2, 3, 4, 5 };

    for (int frame = 1; frame <= 180; frame++) {
        usercmd_s cmd;
        memset(&cmd, 0, sizeof(cmd));
        cmd.serverTime = frame * 16;

        // Simular o jogador caminhando para frente e girando a câmera
        if (frame < 90) {
            cmd.forwardmove = 127; // Andar para frente no bunker
        } else {
            cmd.forwardmove = 127;
            cmd.rightmove = 127;   // Desviar lateralmente
            cmd.angles[1] = 500;   // Girar câmera
        }

        // Atualizar Mundo e Física
        DemoWorld_Update(frame_delta, &cmd);
        BO1_Engine_Frame(frame_delta);

        // Renderizar via Metal 3
        MetalRenderer_BeginFrame();
        MetalRenderer_DrawMesh(bunker_floor, 6, floor_indices, 6);
        MetalRenderer_EndFrame(frame_delta);

        if (frame % 30 == 0) {
            Log_Write(LOG_LEVEL_INFO, "SIM", "Frame %3d | Posicao Cam: (%.1f, %.1f) | Yaw: %.1f | Draw Calls: %u",
                      frame, cam->position.x, cam->position.y, cam->yaw, MetalRenderer_GetStats().total_draw_calls);
        }
    }

    Log_Write(LOG_LEVEL_INFO, "DEMO 3D", "Simulacao 3D independente concluida com exito.");

    // 7. Limpeza
    remove(demo_ff_path);
    DemoWorld_Shutdown();
    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();
    Log_Shutdown();

    printf("=================================================================\n");
    printf("  DEMONSTRACAO 3D INDEPENDENTE (FASE 5A) CONCLUIDA COM SUCESSO!\n");
    printf("=================================================================\n");
    return 0;
}
