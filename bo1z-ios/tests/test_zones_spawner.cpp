#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "bo1_memory.h"
#include "bo1_events.h"
#include "bo1_gamestate.h"
#include "bo1_entity.h"
#include "bo1_zones.h"
#include "bo1_spawner.h"
#include "bo1_player_weapons.h"

int main() {
    printf("[TESTE FASE 7] 3. Gerenciamento de Zonas, Portas, Spawners e IA de Zumbis...\n");

    assert(Hunk_Init(16 * 1024 * 1024) == 1);
    Evt_Init();
    GS_Init();
    assert(G_InitEntities() == 1);
    Zone_Init();
    Spawner_Init();
    PW_Init();

    assert(Zone_LoadMapLayout("bunker51") == 1);
    assert(Zone_GetCount() == 3);
    assert(Zone_GetDoorCount() == 2);
    assert(Zone_GetActiveCount() == 1); // Somente zona inicial ativa
    assert(Zone_IsActive(0) == 1);
    assert(Zone_IsActive(1) == 0);
    assert(Zone_IsActive(2) == 0);
    assert(Spawner_GetPointCount() == 4);
    assert(Spawner_GetActivePointCount() == 2); // Apenas 2 spawners da zona 0 ativos

    // Spawner na zona 1 bloqueada NÃO pode spawnar
    assert(Spawner_ForceSpawnZombie(1) == nullptr);

    float origin[3] = { 0.0f, 0.0f, 0.0f };
    gentity_s* player = PW_SpawnPlayer(origin);
    assert(player != nullptr);
    GS_SetState(GS_FRONTEND_MENU, "init");
    GS_StartRound(1);
    Spawner_BeginRound(1);

    // Sem pontos suficientes (500 < 750), porta deve falhar
    assert(Zone_OpenDoorByName("door_east_wing", player) == 0);
    assert(Zone_IsActive(1) == 0);

    // Conceder pontos e abrir porta -> Zona 1 e seu spawner ativam!
    player->client->score = 1000;
    assert(Zone_OpenDoorByName("door_east_wing", player) == 1);
    assert(player->client->score == 250);
    assert(Zone_IsActive(1) == 1);
    assert(Spawner_GetActivePointCount() == 3);

    // Agora spawn na zona 1 funciona
    gentity_s* z = Spawner_ForceSpawnZombie(1);
    assert(z != nullptr);
    assert(z->zone_id == 1);
    assert(z->ai_state == ZAI_APPROACH_BARRICADE);

    // Simular IA avançando de APPROACH -> BREACH -> CHASE -> ATTACK
    for (int i = 0; i < 60; i++) {
        Spawner_Update(0.05f, player);
        G_RunEntities(0.05f, i * 50);
    }
    assert(z->ai_state == ZAI_CHASE_PLAYER || z->ai_state == ZAI_ATTACK_PLAYER);

    // Limpar zumbis para validar transição automática para ROUND_INTERMISSION
    for (int i = MAX_CLIENTS; i < ENTITYNUM_WORLD; i++) {
        gentity_s* e = G_GetEntity(i);
        if (e && e->inuse && e->eType == ET_ZOMBIE) {
            G_Damage(e, player, 5000, 0);
        }
    }
    // Drenar fila restante da onda 1 e tickar
    for (int step = 0; step < 300; step++) {
        Spawner_Update(0.1f, player);
        for (int i = MAX_CLIENTS; i < ENTITYNUM_WORLD; i++) {
            gentity_s* e = G_GetEntity(i);
            if (e && e->inuse && e->eType == ET_ZOMBIE && !(e->flags & ENT_FLAG_DEAD)) {
                G_Damage(e, player, 5000, 0);
            }
        }
        if (GS_GetSession().current_state == GS_ROUND_INTERMISSION) break;
    }
    assert(GS_GetSession().current_state == GS_ROUND_INTERMISSION);

    // Avançar timer de intermission para Onda 2
    GS_Update(3.5f);
    assert(GS_GetSession().current_state == GS_PLAYING);
    assert(GS_GetSession().current_round == 2);

    Evt_DispatchAll();
    PW_Shutdown();
    Spawner_Shutdown();
    Zone_Shutdown();
    G_ShutdownEntities();
    GS_Shutdown();
    Evt_Shutdown();
    Hunk_Shutdown();

    printf("[PASSOU] test_zones_spawner validado com sucesso!\n");
    return 0;
}
