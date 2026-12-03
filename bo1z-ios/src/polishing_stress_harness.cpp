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
#include "polishing_optimization.h"

int main(int argc, char** argv) {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS: HARNESS DE POLIMENTO E ESTRESSE A16 (FASE 6)\n");
    printf("=================================================================\n\n");

    // 1. Inicializar Subsistemas
    Log_Init("polishing_stress_validation.log");
    Log_Write(LOG_LEVEL_INFO, "STRESS HAWK", "Iniciando sessao de polimento e estresse prolongado (20+ zumbis)...");

    assert(BO1_Engine_Init(128) == 1);
    assert(DemoWorld_Init() == 1);
    assert(Gameplay_Init() == 1);
    assert(Polishing_Init() == 1);
    assert(MetalRenderer_Init(2556, 1179) == 1);

    Log_Write(LOG_LEVEL_INFO, "STRESS HAWK", "Subsistemas prontos para teste de estabilidade.");

    // 2. Executar Teste de Estresse com 25 Zumbis Simultâneos por 15 segundos simulados (escala de validação)
    int stress_ok = Polishing_RunStressTest(25, 15.0f);
    assert(stress_ok == 1);

    // 3. Simular quadros com animação procedural de armas e efeitos visuais
    float frame_delta = 1.0f / 60.0f;
    for (int frame = 1; frame <= 120; frame++) {
        usercmd_s cmd;
        memset(&cmd, 0, sizeof(cmd));
        cmd.forwardmove = 127;
        cmd.rightmove = (frame % 60 < 30) ? 64 : -64; // Movimento lateral (strafe)

        int firing = (frame % 25 == 0);
        if (firing) {
            Polishing_SpawnMuzzleFlash();
        }

        DemoWorld_Update(frame_delta, &cmd);
        Gameplay_Update(frame_delta, &cmd, firing);
        Polishing_Update(frame_delta, &cmd, firing);
        BO1_Engine_Frame(frame_delta);

        MetalRenderer_BeginFrame();
        MetalRenderer_EndFrame(frame_delta);
    }

    Log_Write(LOG_LEVEL_INFO, "STRESS HAWK", "Teste prolongado de animacoes e recuo concluido sem falhas.");

    // 4. Limpeza
    Polishing_Shutdown();
    Gameplay_Shutdown();
    DemoWorld_Shutdown();
    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();
    Log_Shutdown();

    printf("=================================================================\n");
    printf("  HARNESS DE POLIMENTO E ESTRESSE A16 (FASE 6) EXECUTADO COM SUCESSO!\n");
    printf("=================================================================\n");
    return 0;
}
