#include "bo1_engine.h"
#include "bo1_metal_pipeline.h"
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void) {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS - RUNTIME INTEGRADO FASE 8 (ASSETS & MAPAS)\n");
    printf("=================================================================\n");

    const char* src_ff = "/tmp/bo1_phase8_bunker_z8_src.ff";
    const char* docs_dir = "/tmp/bo1_phase8_docs";

    assert(BO1_Engine_Init(64) == 1);
    assert(MetalRenderer_Init(2556, 1179) == 1);

    // 1. Criar FastFile sintético comprimido em zlib com Texturas, Materiais, XModels e Mapa
    assert(DB_CreateSyntheticMapFastFile(src_ff, "bunker_z8", 1) == 1);

    // 2. Simular fluxo legal de importação pelo iOS Files (Documents/zone/)
    Import_SetDocumentsDirectory(docs_dir);
    BO1ImportedFileInfo info;
    assert(Import_CopyLegitimateFastFile(src_ff, "bunker_z8.ff", &info) == 1);
    assert(info.valid_header == 1 && info.is_compressed == 1);

    BO1ImportedFileInfo zones[4];
    uint32_t scanned = Import_ScanZoneDirectory(zones, 4);
    assert(scanned >= 1);

    // 3. Carregar zona importada pelo orquestrador do motor
    assert(BO1_Engine_LoadZone("bunker_z8") == 1);

    BO1EngineStatus est = BO1_Engine_GetStatus();
    BO1AssetAuditReport rep = BO1_Engine_GetLastAssetReport();
    BO1MapStatus mstat = MapLoader_GetStatus();

    assert(est.state == BO1_STATE_IN_GAME);
    assert(rep.ready_for_gameplay == 1);
    assert(rep.ref_missing_count == 0);
    assert(rep.ref_cycle_count == 0);
    assert(Tex_GetCount() >= 4);
    assert(Mat_GetCount() >= 4);
    assert(Model_GetCount() >= 3);
    assert(mstat.loaded == 1 && mstat.brush_count == 6);

    // 4. Testar oclusão de disparo contra parede/pilar central (120..180, 120..180)
    gentity_s* player = PW_GetPlayerEntity();
    assert(player != nullptr);
    player->origin[0] = 60.0f;
    player->origin[1] = 150.0f;
    player->origin[2] = 0.0f;
    player->angles[0] = 0.0f;
    player->angles[1] = 0.0f;

    // Zumbi posicionado atrás do pilar em (260, 150) — disparo deve ser bloqueado pelo pilar!
    gentity_s* z_occluded = Spawner_ForceSpawnZombie(0);
    assert(z_occluded != nullptr && z_occluded->model_asset != nullptr);
    z_occluded->origin[0] = 260.0f;
    z_occluded->origin[1] = 150.0f;
    z_occluded->origin[2] = 0.0f;
    int hp_before = z_occluded->health;
    float aim_x[3] = { 1.0f, 0.0f, 0.0f };
    assert(PW_FireActiveWeapon(aim_x) == 1); // Disparo efetuado, bloqueado pelo pilar
    assert(z_occluded->health == hp_before);

    // Avançar cooldown da arma (0.25s em passos dentro do clamp de 0.1s/frame)
    for (int f = 0; f < 15; f++) {
        BO1_Engine_Frame(1.0f / 60.0f);
    }

    // Posicionar zumbi em linha de visada livre (180, 40) e atirar
    player->origin[0] = 40.0f;
    player->origin[1] = 40.0f;
    gentity_s* z_clear = Spawner_ForceSpawnZombie(0);
    assert(z_clear != nullptr);
    z_clear->origin[0] = 180.0f;
    z_clear->origin[1] = 40.0f;
    z_clear->origin[2] = 0.0f;
    int clear_hp_before = z_clear->health;
    assert(PW_FireActiveWeapon(aim_x) == 2); // Dano aplicado!
    assert(z_clear->health < clear_hp_before);

    // 5. Testar movimentação contra o pilar central por 30 frames (não deve atravessar)
    player->origin[0] = 95.0f;
    player->origin[1] = 150.0f;
    usercmd_s move_cmd;
    memset(&move_cmd, 0, sizeof(move_cmd));
    move_cmd.forwardmove = 127;
    for (int f = 0; f < 30; f++) {
        BO1_Engine_HandleInput(&move_cmd);
        BO1_Engine_Frame(1.0f / 60.0f);
        assert(player->origin[0] <= 120.0f - 15.0f + 0.1f);
    }
    assert(player->origin[0] >= 104.0f);

    // 6. Simular 60 frames com submissão completa ao pipeline Metal 3
    usercmd_s idle_cmd;
    memset(&idle_cmd, 0, sizeof(idle_cmd));
    for (int f = 0; f < 60; f++) {
        BO1_Engine_HandleInput(&idle_cmd);
        BO1_Engine_Frame(1.0f / 60.0f);
        MetalRenderer_BeginFrame();
        MetalRenderScene_SubmitWorld();
        MetalUniforms uniforms;
        MetalRenderer_BuildUniformsForPlayer(&uniforms);
        MetalRenderer_EndFrame(1.0f / 60.0f);
    }

    MetalRendererStats rstats = MetalRenderer_GetStats();
    assert(rstats.map_brushes_submitted == 6);
    assert(rstats.models_submitted >= 1);
    assert(rstats.textures_registered >= 4);

    BO1_Engine_ExecuteCommand("status");

    // Limpeza de arquivos temporários
    remove(src_ff);
    remove("/tmp/bo1_phase8_docs/zone/bunker_z8.ff");
    rmdir("/tmp/bo1_phase8_docs/zone");
    rmdir("/tmp/bo1_phase8_docs");

    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();
    printf("=== RUNTIME INTEGRADO FASE 8 FINALIZADO COM SUCESSO! ===\n");
    return 0;
}
