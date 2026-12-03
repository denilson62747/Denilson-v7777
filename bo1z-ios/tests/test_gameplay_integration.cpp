#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <math.h>
#include "bo1_engine.h"
#include "bo1_metal_pipeline.h"

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "[FALHA] %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        return 1; \
    } \
} while (0)

int main() {
    printf("[TESTE FASE 9] Integracao Completa de Gameplay, MapEnts, Colisao, Ondas e Audio/VFX...\n");

    CHECK(BO1_Engine_Init(64) == 1);
    CHECK(MetalRenderer_Init(2556, 1179) == 1);
    CHECK(BO1_Engine_StartIndependentSession("bunker51_p9") == 1);

    // 1. Verificar carregamento de MAP_ENTS, Zonas, Portas, Spawners, Props e Dependencias
    BO1MapStatus mstat = MapLoader_GetStatus();
    CHECK(mstat.loaded == 1);
    CHECK(mstat.has_map_ents == 1);
    CHECK(mstat.brush_count == 6);
    CHECK(mstat.plane_count == 36);
    CHECK(mstat.ents_zone_count == 3);
    CHECK(mstat.ents_door_count == 2);
    CHECK(mstat.ents_spawner_count == 4);
    CHECK(mstat.ents_prop_count == 4);

    CHECK(Zone_GetCount() == 3);
    CHECK(Zone_GetDoorCount() == 2);
    CHECK(Spawner_GetPointCountInZone(0) == 2);
    CHECK(Spawner_GetPointCountInZone(1) == 1);
    CHECK(Spawner_GetPointCountInZone(2) == 1);

    uint32_t resolved_deps = 0, missing_deps = 0, cycle_deps = 0;
    CHECK(DB_ResolveDependencies(&resolved_deps, &missing_deps, &cycle_deps) == 1);
    CHECK(resolved_deps > 0);
    CHECK(missing_deps == 0);
    CHECK(cycle_deps == 0);

    CHECK(Model_Find("xmodel/door_barricade_synth", nullptr) != nullptr);
    CHECK(Model_Find("xmodel/perk_machine_synth", nullptr) != nullptr);
    CHECK(Model_Find("xmodel/supply_crate_synth", nullptr) != nullptr);
    CHECK(Model_Find("xmodel/weapon_viewmodel_synth", nullptr) != nullptr);
    CHECK(Model_Find("xmodel/zombie_walker_synth", nullptr) != nullptr);

    // Verificar que portas e perks receberam XModels vinculados
    gentity_s* door_ent = G_FindNearestByType(ET_DOOR_TRIGGER, (const float[3]){ 600.0f, 0.0f, 0.0f }, 50.0f);
    CHECK(door_ent != nullptr && door_ent->model_asset != nullptr);
    gentity_s* perk_ent = G_FindNearestByType(ET_PERK_MACHINE, (const float[3]){ 850.0f, -200.0f, 0.0f }, 50.0f);
    CHECK(perk_ent != nullptr && perk_ent->model_asset != nullptr);

    // 2. Verificar colisao do JOGADOR e ZUMBI contra o pilar central [120..180, 120..180]
    gentity_s* player = PW_GetPlayerEntity();
    CHECK(player != nullptr);
    player->origin[0] = 90.0f;
    player->origin[1] = 150.0f;
    player->origin[2] = 0.0f;
    player->angles[0] = 0.0f;
    player->angles[1] = 0.0f;

    usercmd_s move_cmd;
    memset(&move_cmd, 0, sizeof(move_cmd));
    move_cmd.forwardmove = 127;
    for (int i = 0; i < 30; i++) {
        BO1_Engine_HandleInput(&move_cmd);
        BO1_Engine_Frame(1.0f / 60.0f);
    }
    CHECK(player->origin[0] <= 105.5f); // Bloqueado na face X=120 menos raio 15

    // Colocar zumbi do outro lado tentando perseguir atraves do pilar
    gentity_s* z_col = Spawner_ForceSpawnZombie(0);
    CHECK(z_col != nullptr && z_col->model_asset != nullptr);
    player->origin[0] = 225.0f;
    player->origin[1] = 150.0f;
    z_col->origin[0] = 85.0f;
    z_col->origin[1] = 150.0f;
    z_col->origin[2] = 0.0f;
    z_col->ai_state = ZAI_CHASE_PLAYER;

    usercmd_s idle_cmd;
    memset(&idle_cmd, 0, sizeof(idle_cmd));
    for (int i = 0; i < 20; i++) {
        BO1_Engine_HandleInput(&idle_cmd);
        BO1_Engine_Frame(1.0f / 60.0f);
        int inside_pillar = (z_col->origin[0] > 125.0f && z_col->origin[0] < 175.0f &&
                             z_col->origin[1] > 125.0f && z_col->origin[1] < 175.0f);
        CHECK(!inside_pillar);
    }
    // Remover z_col para o proximo teste controlado
    G_Damage(z_col, player, 1000, 1);

    // 3. Verificar oclusao de disparo pelo pilar e acerto direto com Audio/VFX + Metal 3
    gentity_s* z_occ = Spawner_ForceSpawnZombie(0);
    CHECK(z_occ != nullptr);
    player->origin[0] = 60.0f;
    player->origin[1] = 150.0f;
    player->angles[0] = 0.0f;
    player->angles[1] = 0.0f;
    z_occ->origin[0] = 230.0f;
    z_occ->origin[1] = 150.0f;
    z_occ->origin[2] = 0.0f;
    z_occ->health = 90;
    z_occ->ai_state = ZAI_CHASE_PLAYER;

    for (int i = 0; i < 15; i++) BO1_Engine_Frame(1.0f / 60.0f);
    z_occ->origin[0] = 230.0f;
    z_occ->origin[1] = 150.0f;

    float aim_x[3] = { 1.0f, 0.0f, 0.0f };
    int occ_res = PW_FireActiveWeapon(aim_x);
    CHECK(occ_res == 1); // Disparo bloqueado pelo pilar antes de atingir z_occ
    CHECK(z_occ->health == 90);

    // Linha de visada limpa em Y=0
    player->origin[0] = 60.0f;
    player->origin[1] = 0.0f;
    z_occ->origin[0] = 230.0f;
    z_occ->origin[1] = 0.0f;
    z_occ->health = 120;
    for (int i = 0; i < 15; i++) BO1_Engine_Frame(1.0f / 60.0f);
    z_occ->origin[0] = 230.0f;
    z_occ->origin[1] = 0.0f;

    CHECK(PW_SwitchWeapon(1) == 1); // MP40-Proto (90 dmg, 1.5x headshot = 135)
    int hit_res = PW_FireActiveWeapon(aim_x);
    CHECK(hit_res == 2);
    CHECK(z_occ->health == 0);
    BO1_Engine_Frame(1.0f / 60.0f);

    BO1PlayerHUDState hud_hit = PW_GetHUDState();
    CHECK(hud_hit.hitmarker_active == 1);

    BO1AudioVFXStatus avx = AudioVFX_GetStatus();
    CHECK(avx.audio_events_emitted >= 2);
    CHECK(avx.vfx_spawned >= 2);
    CHECK(avx.active_particles >= 1);

    BO1AudioEvent aevt;
    int polled_audio = 0;
    while (AudioVFX_PollAudioEvent(&aevt)) {
        uint32_t scount = 0;
        const int16_t* pcm = AudioVFX_GetSoundPCM(aevt.sound_id, &scount);
        CHECK(pcm != nullptr && scount > 100);
        polled_audio++;
    }
    CHECK(polled_audio >= 2);

    MetalRenderer_BeginFrame();
    uint32_t submitted = MetalRenderScene_SubmitWorld();
    MetalRenderer_EndFrame(1.0f / 60.0f);
    MetalRendererStats mstats = MetalRenderer_GetStats();
    CHECK(submitted >= 4);
    CHECK(mstats.map_brushes_submitted == 6);
    CHECK(mstats.models_submitted >= 5); // portas + perks + wallbuys + viewmodel

    // 4. Verificar progressao automatica de onda (Round 1 -> Intermission -> Round 2)
    for (int step = 0; step < 900; step++) {
        for (int e = MAX_CLIENTS; e < ENTITYNUM_WORLD; e++) {
            gentity_s* ent = G_GetEntity(e);
            if (ent && ent->inuse && ent->eType == ET_ZOMBIE && !(ent->flags & ENT_FLAG_DEAD)) {
                G_Damage(ent, player, 1000, 1);
            }
        }
        BO1_Engine_Frame(1.0f / 60.0f);
        if (GS_GetSession().current_state == GS_ROUND_INTERMISSION) break;
    }
    CHECK(GS_GetSession().current_state == GS_ROUND_INTERMISSION);

    // Avancar 3.2s para iniciar Round 2 automaticamente
    for (int f = 0; f < 195; f++) {
        BO1_Engine_Frame(1.0f / 60.0f);
    }
    BO1GameSessionState gs2 = GS_GetSession();
    BO1SpawnerStats sp2 = Spawner_GetStats();
    CHECK(gs2.current_state == GS_PLAYING);
    CHECK(gs2.current_round == 2);
    CHECK(sp2.current_round == 2);
    CHECK(sp2.round_zombie_health == 250);
    CHECK(sp2.zombies_alive + sp2.zombies_remaining_in_round == 10);

    // 5. Verificar Wallbuy, Porta e Perk + Reinicio de Partida
    player->client->score += 5000;
    player->client->total_score += 5000;
    GS_AddScore(5000);
    PW_SwitchWeapon(0); // voltar ao slot 0 antes de testar wallbuy
    player->origin[0] = 200.0f;
    player->origin[1] = 250.0f;
    BO1PlayerHUDState hud_wb = PW_GetHUDState();
    CHECK(strstr(hud_wb.interact_prompt, "MP40") != nullptr);
    CHECK(PW_TryInteractNearest() == 1);
    CHECK(PW_GetHUDState().active_slot == 1);

    player->origin[0] = 590.0f;
    player->origin[1] = 0.0f;
    CHECK(PW_TryInteractNearest() == 1); // Abrir door_east_wing
    CHECK(Zone_IsActive(1) == 1);

    player->origin[0] = 850.0f;
    player->origin[1] = -200.0f;
    CHECK(PW_TryInteractNearest() == 1); // Comprar Juggernog
    CHECK(player->max_health == 250);

    CHECK(BO1_Engine_RestartMatch() == 1);
    BO1PlayerHUDState hud_rst = PW_GetHUDState();
    CHECK(hud_rst.current_round == 1);
    CHECK(hud_rst.health == 100 && hud_rst.max_health == 100);
    CHECK(hud_rst.score == 500);
    CHECK(Zone_IsActive(1) == 0);

    MetalRenderer_Shutdown();
    BO1_Engine_Shutdown();

    printf("[PASSOU] test_gameplay_integration validado (Ondas 1->2, Colisoes, Oclusao, Audio/VFX, Metal 3 e Restart)!\n");
    return 0;
}
