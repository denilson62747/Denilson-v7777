#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "bo1_memory.h"
#include "bo1_events.h"
#include "bo1_entity.h"

int main() {
    printf("[TESTE FASE 7] 1. Sistema de Entidades e ABI 32-bit via ArenaPtr...\n");

    // 1. Verificar ABI de tamanhos/offsets em tempo de execução e compilação
    assert(sizeof(playerState_s) == 84);
    assert(sizeof(gclient_s) == 192);
    assert(sizeof(gentity_s) == 136);
    assert(offsetof(gentity_s, client) == 0x74);
    assert(offsetof(gentity_s, parent) == 0x78);

    assert(Hunk_Init(16 * 1024 * 1024) == 1);
    Evt_Init();
    assert(G_InitEntities() == 1);

    // 2. Vincular jogador e validar ArenaPtr bidirecional (gentity_s <-> gclient_s)
    float origin[3] = { 10.0f, 20.0f, 0.0f };
    gentity_s* player = G_BindPlayerClient(0, origin);
    assert(player != nullptr);
    assert(player->number == 0);
    assert(player->eType == ET_PLAYER);
    assert(player->client != nullptr);
    assert(player->client.raw_offset() != 0);
    assert(player->client->self_ent.get() == player);
    assert(player->client->score == 500);

    // 3. Criar entidade zumbi e linkar parent via ArenaPtr
    gentity_s* z = G_Spawn(ET_ZOMBIE, "actor_zombie_walker", "z_target_1");
    assert(z != nullptr);
    assert(z->number >= MAX_CLIENTS);
    z->flags = ENT_FLAG_SOLID | ENT_FLAG_TAKEDAMAGE;
    z->health = 150;
    z->max_health = 150;
    z->origin[0] = 200.0f;
    z->origin[1] = 20.0f;
    z->origin[2] = 0.0f;
    z->parent = player;
    assert(z->parent.get() == player);
    assert(G_FindByTargetname("z_target_1") == z);

    // 4. Testar Ray-AABB (G_TraceEntities) mirando no tronco/cabeça do zumbi
    float start[3] = { 10.0f, 20.0f, 58.0f };
    float dir[3]   = { 1.0f, 0.0f, 0.0f };
    BO1TraceResult tr;
    int hit = G_TraceEntities(start, dir, 1000.0f, player->number, &tr);
    assert(hit == 1);
    assert(tr.entity_num == z->number);
    assert(tr.hit_pos[0] > 180.0f && tr.hit_pos[0] < 190.0f);

    // 5. Aplicar dano letal com bônus crítico (hit_zone = 1)
    int dmg_res = G_Damage(z, player, 100, 1); // 100 * 1.5 = 150 -> morte!
    assert(dmg_res == 2);
    assert(z->health == 0);
    assert((z->flags & ENT_FLAG_DEAD) != 0);
    assert(player->client->kills == 1);
    assert(player->client->headshots == 1);
    assert(player->client->score == 600);

    // 6. Garantir que entidade morta não bloqueia novos traços
    int hit_after_death = G_TraceEntities(start, dir, 1000.0f, player->number, &tr);
    assert(hit_after_death == 0);

    // 7. Liberar e conferir estatísticas
    G_FreeEntity(z);
    BO1EntityStats st = G_GetEntityStats();
    assert(st.total_freed == 1);
    assert(st.player_count == 1);
    assert(st.zombie_count == 0);

    G_ShutdownEntities();
    Evt_Shutdown();
    Hunk_Shutdown();
    printf("[PASSOU] test_entity_system validado com sucesso!\n");
    return 0;
}
