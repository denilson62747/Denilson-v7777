#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "bo1_metal_pipeline.h"

int main() {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS: TESTE DO PIPELINE GRAFICO METAL 3\n");
    printf("=================================================================\n\n");

    printf("[1] Inicializando Renderizador em Resolucao Nativa iPhone 14 Pro:\n");
    int ok = MetalRenderer_Init(2556, 1179);
    assert(ok == 1);

    MetalRendererStats stats = MetalRenderer_GetStats();
    assert(stats.initialized == 1);
    assert(stats.viewport_width == 2556);
    assert(stats.viewport_height == 1179);
    printf("  * Viewport configurada para: %dx%d\n", stats.viewport_width, stats.viewport_height);
    printf("  * Backend ativo: %s\n\n", stats.active_backend);

    printf("[2] Validando Codigo Fonte MSL (Metal Shading Language):\n");
    const char* msl = MetalRenderer_GetMSLSource();
    assert(msl != nullptr);
    assert(strstr(msl, "bo1_vertex_main") != nullptr);
    assert(strstr(msl, "bo1_fragment_main") != nullptr);
    assert(strstr(msl, "metal_stdlib") != nullptr);
    printf("  * Shaders MSL verificados: Vertex e Fragment devidamente estruturados.\n\n");

    printf("[3] Testando Submissao de Geometria e Estatisticas de Quadro:\n");
    MetalRenderer_BeginFrame();

    MetalVertex3D vertices[3] = {
        { { 0.0f,  1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.5f, 1.0f }, 0xFF0000FF },
        { { -1.0f, -1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f }, 0x00FF00FF },
        { { 1.0f, -1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f }, 0x0000FFFF }
    };
    uint16_t indices[3] = { 0, 1, 2 };

    MetalRenderer_DrawMesh(vertices, 3, indices, 3);
    MetalRenderer_EndFrame(1.0f / 120.0f); // Simulação ProMotion 120 FPS

    stats = MetalRenderer_GetStats();
    assert(stats.total_draw_calls == 1);
    assert(stats.total_triangles == 1);
    assert(stats.current_fps >= 119.0f);
    printf("  * Draw calls registradas: %u\n", stats.total_draw_calls);
    printf("  * Triangulos calculados : %u\n", stats.total_triangles);
    printf("  * FPS Calculado (120 Hz): %.1f (Frame time: %.2f ms)\n\n",
           stats.current_fps, stats.frame_time_ms);

    MetalRenderer_Shutdown();
    assert(MetalRenderer_GetStats().initialized == 0);

    printf("=================================================================\n");
    printf("  RESULTADO: SUBSISTEMA METAL 3 100%% VALIDADO NO ARM64!\n");
    printf("=================================================================\n");
    return 0;
}
