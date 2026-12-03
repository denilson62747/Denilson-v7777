#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "bo1_engine.h"
#include "bo1_metal_pipeline.h"

int main() {
    printf("[TESTE FASE 7] 4. Assets, Dependencias, Armas e Integracao Metal 3...\n");

    assert(BO1_Engine_Init(64) == 1);
    assert(MetalRenderer_Init(2556, 1179) == 1);

    // 1. Testar auditoria com FastFile ausente -> deve reportar dependências faltando sem travar
    const char* ff_missing = "zone/nao_existe_teste.ff";
    BO1AssetAuditReport rep_missing = Assets_LoadAndAuditZone("zombie_theater", ff_missing);
    assert(rep_missing.ready_for_gameplay == 0);
    assert(rep_missing.missing_required_count == 4);
    assert(rep_missing.missing_optional_count == 1);

    // 2. Criar FastFile sintético independente e validar resolução completa das dependências
    const char* ff_path = "phase7_test_synthetic.ff";
    assert(DB_CreateSyntheticFastFile(ff_path, "bunker51") == 1);
    assert(BO1_Engine_LoadZoneFromFile("bunker51", ff_path) == 1);

    BO1AssetAuditReport rep_ok = BO1_Engine_GetLastAssetReport();
    assert(rep_ok.ready_for_gameplay == 1);
    assert(rep_ok.resolved_count == 4);
    assert(rep_ok.missing_required_count == 0);

    // 3. Validar disparo de arma com raycast G_TraceEntities contra zumbi spawnado
    gentity_s* player = PW_GetPlayerEntity();
    assert(player != nullptr);

    gentity_s* target = Spawner_ForceSpawnZombie(0);
    assert(target != nullptr);
    target->origin[0] = 250.0f;
    target->origin[1] = 0.0f;
    target->origin[2] = 0.0f;
    target->health = 90;
    target->ai_state = ZAI_CHASE_PLAYER;

    // Mirar diretamente no tronco do zumbi (eye_pos z=56 -> z~36 em X=250) para validar dano base (45)
    float aim_torso[3] = { 1.0f, 0.0f, -0.08f };
    assert(PW_FireActiveWeapon(aim_torso) == 2); // Hit confirmado no tronco (45 dmg -> restam 45 HP)
    assert(target->health == 45);
    assert(PW_GetHUDState().clip_ammo == 7);

    // Trocar para MP40-Proto (90 dmg), avançar 15 quadros (0.25s) para expirar cooldown e eliminar
    float aim_head[3] = { 1.0f, 0.0f, 0.0f };
    assert(PW_SwitchWeapon(1) == 1);
    for (int i = 0; i < 15; i++) {
        BO1_Engine_Frame(1.0f / 60.0f);
    }
    assert(PW_FireActiveWeapon(aim_head) == 2);
    assert(target->health == 0);
    assert(PW_GetHUDState().kills == 1);

    // Testar recarga completa após cooldown/duração
    assert(PW_StartReload() == 1);
    assert(PW_GetHUDState().is_reloading == 1);
    for (int i = 0; i < 120; i++) {
        BO1_Engine_Frame(1.0f / 60.0f);
    }
    assert(PW_GetHUDState().is_reloading == 0);
    assert(PW_GetHUDState().clip_ammo == 32);

    // 4. Validar submissão de geometria das entidades no renderizador Metal 3
    MetalRenderer_BeginFrame();
    uint32_t submitted = MetalRenderScene_SubmitWorld();
    MetalRenderer_EndFrame(1.0f / 60.0f);

    MetalRendererStats mstats = MetalRenderer_GetStats();
    assert(submitted >= 4); // Portas, perk, wallbuy, spawners
    assert(mstats.entities_submitted == submitted);
    assert(mstats.total_draw_calls == submitted + 1); // +1 do piso
    assert(mstats.total_triangles > 10);

    uint32_t vcount = 0, icount = 0;
    const MetalVertex3D* verts = MetalRenderer_GetStagingVertices(&vcount);
    const uint16_t* indices = MetalRenderer_GetStagingIndices(&icount);
    assert(verts != nullptr && vcount > 0);
    assert(indices != nullptr && icount > 0);

    MetalUniforms uniforms;
    MetalRenderer_BuildUniformsForPlayer(&uniforms);
    // Projetar ponto (250, 0, 56) à frente do jogador usando layout column-major do Metal
    float pt[4] = { 250.0f, 0.0f, 56.0f, 1.0f };
    float clip[4] = { 0, 0, 0, 0 };
    for (int r = 0; r < 4; r++) {
        clip[r] = uniforms.modelViewProjection[0][r] * pt[0] +
                  uniforms.modelViewProjection[1][r] * pt[1] +
                  uniforms.modelViewProjection[2][r] * pt[2] +
                  uniforms.modelViewProjection[3][r] * pt[3];
    }
    assert(clip[3] > 200.0f);
    float ndc_z = clip[2] / clip[3];
    assert(ndc_z > 0.0f && ndc_z < 1.0f);

    remove(ff_path);
    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();

    printf("[PASSOU] test_assets_weapons_metal validado com sucesso (Entidades Metal: %u, Triangulos: %u)!\n",
           mstats.entities_submitted, mstats.total_triangles);
    return 0;
}
