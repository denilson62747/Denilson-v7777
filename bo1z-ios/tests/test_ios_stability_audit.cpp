#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "bo1_engine.h"
#include "bo1_metal_pipeline.h"
#include "xcode_gen.h"

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "[FALHA] %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        return 1; \
    } \
} while (0)

int main() {
    printf("[TESTE FASE 10] Auditoria de Estabilidade, Memoria Hunk, ArenaPtr, Cargas e Ciclo de Vida iOS...\n");

    // =========================================================================
    // 1. Auditoria de Memoria Hunk & Protecao ArenaPtr
    // =========================================================================
    CHECK(BO1_Engine_Init(64) == 1);
    CHECK(MetalRenderer_Init(2556, 1179) == 1);

    // Verificar rejeicao de alocacoes invalidas e overflow sem corromper o Hunk
    CHECK(Hunk_AllocLow(-1, "invalid_neg") == nullptr);
    CHECK(Hunk_AllocLow(0, "invalid_zero") == nullptr);
    CHECK(Hunk_AllocLow(0x7fffffff, "invalid_overflow") == nullptr);

    // Testar ponteiro fora da arena (nao deve passar em ArenaPtr<T>)
    uint32_t dummy_stack_var = 0x12345678u;
    ArenaPtr<uint32_t> bad_ptr;
    ArenaPtr_ResetInvalidCount();
    bad_ptr = &dummy_stack_var;
    CHECK(bad_ptr.is_null() == true);
    CHECK(bad_ptr.is_valid() == false);
    CHECK(bad_ptr.get() == nullptr);
    CHECK(ArenaPtr_GetInvalidCount() >= 1);

    ArenaPtr<uint32_t> corrupted_offset(0x7FFFFFFFu);
    CHECK(corrupted_offset.is_valid() == false);
    CHECK(corrupted_offset.get() == nullptr);
    ArenaPtr_ResetInvalidCount();

    // Testar FreeTempMemory com ponteiro fora da pilha temp (nao deve abortar nem corromper)
    Hunk_FreeTempMemory(&dummy_stack_var);
    CHECK(ArenaPtr_GetInvalidCount() >= 1);
    ArenaPtr_ResetInvalidCount();

    uint32_t hunk_blocks = 0;
    CHECK(Hunk_ValidateIntegrity(&hunk_blocks) == 1);
    CHECK(hunk_blocks >= 2);
    CHECK(G_ValidateArenaReferences() == 0);
    uint32_t sub_count_base = Evt_GetSubscriberCount();
    CHECK(sub_count_base == 1); // Apenas AudioVFX ativo

    // Capturar marca base do Hunk antes do ciclo de carga/descarga de zonas
    size_t hunk_mark_before_cycles = Hunk_GetLowMark();
    printf("  [1/4] Hunk e ArenaPtr auditados: blocks=%u, base_mark=%zu bytes, subs=%u\n",
           hunk_blocks, hunk_mark_before_cycles, sub_count_base);

    // =========================================================================
    // 2. Ciclo Repetido Load/Unload (10 ciclos) + RestartMatch (5 ciclos) -> 0 bytes leaked
    // =========================================================================
    uint32_t prev_tex_gen = MetalRenderer_GetTextureGeneration();
    for (int cycle = 0; cycle < 10; cycle++) {
        CHECK(BO1_Engine_StartIndependentSession("bunker51_stability") == 1);
        CHECK(MetalRenderer_GetTextureCount() > 0);
        uint32_t gen_after_load = MetalRenderer_GetTextureGeneration();
        CHECK(gen_after_load > prev_tex_gen);

        for (int f = 0; f < 120; f++) {
            usercmd_s cmd;
            memset(&cmd, 0, sizeof(cmd));
            cmd.serverTime = (f + 1) * 16;
            cmd.forwardmove = (int8_t)((f % 20 < 10) ? 80 : -80);
            BO1_Engine_HandleInput(&cmd);
            BO1_Engine_Frame(1.0f / 60.0f);

            MetalRenderer_BeginFrame();
            MetalRenderScene_SubmitWorld();
            MetalRenderer_EndFrame(1.0f / 60.0f);
        }

        CHECK(Hunk_ValidateIntegrity(nullptr) == 1);
        CHECK(G_ValidateArenaReferences() == 0);
        CHECK(ArenaPtr_GetInvalidCount() == 0);

        CHECK(BO1_Engine_UnloadZone() == 1);
        size_t mark_after_unload = Hunk_GetLowMark();
        CHECK(mark_after_unload == hunk_mark_before_cycles);
        CHECK(MetalRenderer_GetTextureCount() == 0);
        CHECK(Evt_GetSubscriberCount() == sub_count_base);
        prev_tex_gen = MetalRenderer_GetTextureGeneration();
    }

    // 5 ciclos de RestartMatch na mesma zona
    CHECK(BO1_Engine_StartIndependentSession("bunker51_restart_audit") == 1);
    size_t match_mark_first = 0;
    for (int r = 0; r < 5; r++) {
        for (int f = 0; f < 30; f++) {
            BO1_Engine_Frame(1.0f / 60.0f);
        }
        CHECK(BO1_Engine_RestartMatch() == 1);
        if (r == 0) {
            match_mark_first = Hunk_GetLowMark();
        } else {
            CHECK(Hunk_GetLowMark() == match_mark_first);
        }
        CHECK(Hunk_ValidateIntegrity(nullptr) == 1);
        CHECK(G_ValidateArenaReferences() == 0);
    }
    printf("  [2/4] 10 ciclos Load/Unload e 5 ciclos RestartMatch concluidos com 0 bytes vazados.\n");

    // =========================================================================
    // 3. Auditoria de Colisao, Raycast, IA e Batching Metal com 0, 10 e 32 zumbis
    // =========================================================================
    // Cenario A: 0 zumbis
    CHECK(BO1_Engine_RestartMatch() == 1);
    MetalRenderer_BeginFrame();
    MetalRenderScene_SubmitWorld();
    MetalRenderer_EndFrame(1.0f / 60.0f);
    MetalRendererStats m0 = MetalRenderer_GetStats();
    CHECK(m0.batched_draw_calls > 0);
    CHECK(m0.batched_draw_calls <= m0.total_draw_calls);

    // Cenario B: 10 zumbis + raycast preciso + colisao
    gentity_s* player = PW_GetPlayerEntity();
    CHECK(player != nullptr);
    player->origin[0] = 0.0f;
    player->origin[1] = 0.0f;
    player->origin[2] = 0.0f;
    for (int i = 0; i < 10; i++) {
        CHECK(Spawner_ForceSpawnZombie(-1) != nullptr);
    }
    CHECK(G_GetEntityStats().zombie_count == 10);

    // Posicionar um zumbi diretamente na mira (eixo +X) para validar G_TraceEntities
    gentity_s* target_z = nullptr;
    for (int i = MAX_CLIENTS; i < ENTITYNUM_WORLD; i++) {
        gentity_s* e = G_GetEntity(i);
        if (e && e->inuse && e->eType == ET_ZOMBIE) {
            target_z = e;
            break;
        }
    }
    CHECK(target_z != nullptr);
    target_z->origin[0] = 95.0f;
    target_z->origin[1] = 0.0f;
    target_z->origin[2] = 0.0f;

    float ray_start[3] = { 0.0f, 0.0f, 36.0f };
    float ray_dir[3]   = { 1.0f, 0.0f, 0.0f };
    BO1TraceResult tr;
    CHECK(G_TraceEntities(ray_start, ray_dir, 500.0f, player->number, &tr) == 1);
    CHECK(tr.hit == 1);
    CHECK(tr.entity_num == target_z->number);

    // Cenario C: 32 zumbis simultaneos (limite maximo da Fase 10)
    for (int i = 10; i < MAX_ACTIVE_ZOMBIES_DIR; i++) {
        CHECK(Spawner_ForceSpawnZombie(-1) != nullptr);
    }
    // 33o deve respeitar o teto MAX_ACTIVE_ZOMBIES_DIR
    CHECK(Spawner_ForceSpawnZombie(-1) == nullptr);
    CHECK(G_GetEntityStats().zombie_count == MAX_ACTIVE_ZOMBIES_DIR);

    for (int f = 0; f < 180; f++) {
        BO1_Engine_Frame(1.0f / 60.0f);
    }

    // Verificar limites de mapa, ausencia de NaNs e separacao suave entre zumbis ativos
    gentity_s* zlist[MAX_ACTIVE_ZOMBIES_DIR];
    int zfound = 0;
    for (int i = MAX_CLIENTS; i < ENTITYNUM_WORLD && zfound < MAX_ACTIVE_ZOMBIES_DIR; i++) {
        gentity_s* e = G_GetEntity(i);
        if (e && e->inuse && e->eType == ET_ZOMBIE && !(e->flags & ENT_FLAG_DEAD)) {
            CHECK(isfinite(e->origin[0]) && isfinite(e->origin[1]) && isfinite(e->origin[2]));
            CHECK(e->origin[0] >= -950.0f && e->origin[0] <= 1250.0f);
            CHECK(e->origin[1] >= -950.0f && e->origin[1] <= 950.0f);
            zlist[zfound++] = e;
        }
    }
    CHECK(zfound > 0);
    int collapsed_pairs = 0;
    for (int a = 0; a < zfound; a++) {
        for (int b = a + 1; b < zfound; b++) {
            float dx = zlist[a]->origin[0] - zlist[b]->origin[0];
            float dy = zlist[a]->origin[1] - zlist[b]->origin[1];
            if ((dx * dx + dy * dy) < 1.0f) {
                collapsed_pairs++;
            }
        }
    }
    CHECK(collapsed_pairs == 0);

    // Verificar eficiencia do Draw Batching Metal com 32 zumbis
    MetalRenderer_BeginFrame();
    MetalRenderScene_SubmitWorld();
    MetalRenderer_EndFrame(1.0f / 60.0f);
    MetalRendererStats m32 = MetalRenderer_GetStats();
    uint32_t batch_count = 0;
    const MetalDrawBatch* batches = MetalRenderer_GetDrawBatches(&batch_count);
    CHECK(batches != nullptr && batch_count == m32.batched_draw_calls);
    CHECK(m32.batched_draw_calls < m32.total_draw_calls);
    CHECK(m32.batched_draw_calls <= m32.total_draw_calls - (uint32_t)(zfound - 1));
    printf("  [3/4] Carga maxima (%d zumbis): total_draws=%u -> batched_draws=%u, collapsed=%d.\n",
           zfound, m32.total_draw_calls, m32.batched_draw_calls, collapsed_pairs);

    // =========================================================================
    // 4. Ciclo de Vida (Pausa Manual vs Interrupcao OS), Telemetria Real & Xcode
    // =========================================================================
    // 4a. Jogo ativo -> Interrupcao OS -> Retomada OS
    CHECK(GS_GetSession().current_state == GS_PLAYING);
    BO1_Engine_HandleInterruption(1);
    CHECK(GS_GetSession().current_state == GS_PAUSED);
    CHECK(BO1_Engine_GetStatus().paused_by_interruption == 1);
    BO1_Engine_HandleInterruption(0);
    CHECK(GS_GetSession().current_state == GS_PLAYING);
    CHECK(BO1_Engine_GetStatus().paused_by_interruption == 0);

    // 4b. Pausa manual nao deve ser desfeita ao retornar de interrupcao OS
    BO1_Engine_Pause();
    CHECK(GS_GetSession().current_state == GS_PAUSED);
    BO1_Engine_HandleInterruption(1);
    BO1_Engine_HandleInterruption(0);
    CHECK(GS_GetSession().current_state == GS_PAUSED);
    BO1_Engine_Resume();
    CHECK(GS_GetSession().current_state == GS_PLAYING);

    // 4c. Game Over nao deve voltar a GS_PLAYING apos interrupcao OS
    GS_SetState(GS_GAME_OVER, "audit_gameover");
    BO1_Engine_HandleInterruption(1);
    BO1_Engine_HandleInterruption(0);
    CHECK(GS_GetSession().current_state == GS_GAME_OVER);

    // 4d. Aviso de memoria + telemetria real (sem valores falsos)
    BO1_Engine_OnMemoryWarning();
    HardwareTelemetry tel = Telemetry_GetStats();
    CHECK(tel.total_frames > 0);
    CHECK(tel.current_fps > 0.0f);
    CHECK(tel.hunk_allocated_bytes > 0);
#if !defined(__APPLE__)
    // Em Linux, estado termico nao deve ser inventado como Nominal (0)
    CHECK(tel.thermal_available == 0);
    CHECK(tel.thermal_state == -1);
#endif
    Telemetry_SetThermalState(2);
    HardwareTelemetry tel_upd = Telemetry_GetStats();
    CHECK(tel_upd.thermal_available == 1);
    CHECK(tel_upd.thermal_state == 2);

    // 4e. Geracao de projeto Xcode atualizado (sem -lz, com Info.plist)
    CHECK(XcodeGen_GenerateProject() == 1);
    printf("  [4/4] Interrupcoes, telemetria real (RAM=%d, CPU=%d, Thermal=%d) e Xcode OK.\n",
           tel.ram_available, tel.cpu_available, tel.thermal_available);

    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();
    CHECK(ArenaPtr_GetInvalidCount() == 0);

    printf("[OK] Auditoria completa da Fase 10 aprovada!\n");
    return 0;
}
