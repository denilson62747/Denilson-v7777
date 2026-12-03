#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "bo1_engine.h"
#include "bo1_fastfile.h"
#include "bo1_metal_pipeline.h"

int main(int argc, char** argv) {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS: HARNESS DE TESTE DO APLICATIVO NATIVO\n");
    printf("=================================================================\n\n");

    printf("[1] Inicializando Motor Integrado (128 MB Hunk Arena):\n");
    int init_ok = BO1_Engine_Init(128);
    assert(init_ok == 1);
    printf("  * Motor Inicializado com Sucesso.\n\n");

    printf("[2] Gerando e Carregando FastFile Sintetico de Teste:\n");
    const char* test_ff_path = "test_synthetic_zone.ff";
    int gen_ok = DB_CreateSyntheticFastFile(test_ff_path, "synthetic_zombie_zone");
    assert(gen_ok == 1);

    FastFileStatus ff_status;
    int load_ok = DB_LoadFastFile(test_ff_path, &ff_status);
    assert(load_ok == 1);
    printf("  * FastFile Carregado: %u assets registrados no Hunk.\n", ff_status.asset_count);
    assert(ff_status.asset_count == 4);

    // Validar busca de asset
    XAssetEntry gsc_asset;
    int find_ok = DB_FindXAsset(ASSET_TYPE_RAWFILE, "scripts/sp/mod_init.gsc", &gsc_asset);
    assert(find_ok == 1);
    printf("  * Asset DB_FindXAsset(\"scripts/sp/mod_init.gsc\"): ENCONTRADO (Tamanho: %u bytes)\n\n",
           gsc_asset.data_size);

    printf("[3] Inicializando Pipeline Grafico Metal 3 (iPhone 14 Pro: 2556x1179):\n");
    int metal_ok = MetalRenderer_Init(2556, 1179);
    assert(metal_ok == 1);
    printf("  * Metal 3 Pipeline: ATIVO\n\n");

    printf("[4] Executando Ciclo de Loop do Aplicativo (60 Quadros Simulados):\n");
    float frame_delta = 1.0f / 60.0f;

    // Criar geometria de teste (Cubo 3D / Quad)
    MetalVertex3D test_quad[4] = {
        { { -10.0f,  10.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f }, 0xFFFFFFFF },
        { { -10.0f, -10.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f }, 0xFFFFFFFF },
        { {  10.0f, -10.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f }, 0xFFFFFFFF },
        { {  10.0f,  10.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f }, 0xFFFFFFFF }
    };
    uint16_t test_indices[6] = { 0, 1, 2, 0, 2, 3 };

    for (int frame = 1; frame <= 60; frame++) {
        // Simular entrada touch no frame 30
        if (frame == 30) {
            usercmd_s touch_cmd;
            memset(&touch_cmd, 0, sizeof(touch_cmd));
            touch_cmd.serverTime = frame * 16;
            touch_cmd.forwardmove = 127; // Joystick esquerdo para frente
            touch_cmd.buttons |= (1 << 0); // Botão de disparo (+attack)
            BO1_Engine_HandleInput(&touch_cmd);
            printf("  [Frame %d] Evento de Toque Multitouch Injetado (Mover para Frente + Disparo).\n", frame);
        }

        // Executar quadro do motor
        BO1_Engine_Frame(frame_delta);

        // Renderizar quadro no Metal
        MetalRenderer_BeginFrame();
        MetalRenderer_DrawMesh(test_quad, 4, test_indices, 6);
        MetalRenderer_EndFrame(frame_delta);
    }
    printf("  * 60 Quadros Executados com Sucesso.\n\n");

    printf("[5] Relatorio Final de Status do Motor e GPU:\n");
    BO1EngineStatus eng_status = BO1_Engine_GetStatus();
    MetalRendererStats gpu_stats = MetalRenderer_GetStats();

    printf("  * Quadros Processados Engine : %d\n", eng_status.frame_count);
    printf("  * FPS Calculado             : %.1f\n", eng_status.current_fps);
    printf("  * Hunk Utilizado na Arena   : %zu KB\n", eng_status.hunk_used_kb);
    printf("  * Draw Calls por Quadro     : %u\n", gpu_stats.total_draw_calls);
    printf("  * Triangulos por Quadro     : %u\n", gpu_stats.total_triangles);
    printf("  * Backend GPU               : %s\n\n", gpu_stats.active_backend);

    assert(eng_status.frame_count == 60);
    assert(gpu_stats.total_draw_calls == 1);
    assert(gpu_stats.total_triangles == 2);

    // Limpeza
    remove(test_ff_path);
    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();

    printf("=================================================================\n");
    printf("  HARNESS DO APLICATIVO NATIVO VALIDADO COM SUCESSO NO ARM64!\n");
    printf("=================================================================\n");
    return 0;
}
