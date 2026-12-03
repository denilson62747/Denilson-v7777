#include "bo1_spawner.h"
#include "bo1_zones.h"
#include "bo1_events.h"
#include "bo1_gamestate.h"
#include "bo1_math.h"
#include "bo1_asset_loaders.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static BO1SpawnPoint s_points[MAX_SPAWN_POINTS];
static uint32_t s_pointCount = 0;
static BO1SpawnerStats s_stats;
static int s_spawnerInitialized = 0;
static uint32_t s_roundRobinIdx = 0;

const char* Spawner_AIStateName(int32_t ai_state) {
    switch (ai_state) {
        case ZAI_IDLE:               return "IDLE";
        case ZAI_SPAWNING:           return "SPAWNING";
        case ZAI_APPROACH_BARRICADE: return "APPROACH_BARRICADE";
        case ZAI_BREACH_BARRICADE:   return "BREACH_BARRICADE";
        case ZAI_CHASE_PLAYER:       return "CHASE_PLAYER";
        case ZAI_ATTACK_PLAYER:      return "ATTACK_PLAYER";
        case ZAI_DEAD:               return "DEAD";
        default:                     return "UNKNOWN";
    }
}

void Spawner_Init(void) {
    memset(s_points, 0, sizeof(s_points));
    memset(&s_stats, 0, sizeof(s_stats));
    s_pointCount = 0;
    s_roundRobinIdx = 0;
    s_stats.spawn_interval_sec = 1.5f;
    s_spawnerInitialized = 1;
    printf("[BO1 SPAWNER] Diretor de ondas e IA de zumbis inicializado.\n");
}

void Spawner_Shutdown(void) {
    s_pointCount = 0;
    s_spawnerInitialized = 0;
    printf("[BO1 SPAWNER] Diretor de ondas encerrado.\n");
}

int Spawner_RegisterPoint(int32_t zone_id, const float origin[3], int32_t has_barricade) {
    if (!s_spawnerInitialized || s_pointCount >= MAX_SPAWN_POINTS || !origin) return -1;

    int32_t id = (int32_t)s_pointCount;
    BO1SpawnPoint* sp = &s_points[s_pointCount++];
    memset(sp, 0, sizeof(BO1SpawnPoint));
    sp->spawner_id = id;
    sp->zone_id = zone_id;
    VectorCopy(origin, sp->origin);
    sp->has_barricade = has_barricade;
    sp->barricade_health = has_barricade ? 60 : 0;

    gentity_s* ent = G_Spawn(ET_SPAWNER, "actor_spawner_zombie", nullptr);
    if (ent) {
        ent->zone_id = zone_id;
        VectorCopy(origin, ent->origin);
        sp->entity_num = ent->number;
    } else {
        sp->entity_num = ENTITYNUM_NONE;
    }
    return id;
}

static int32_t CalculateRoundHealth(int32_t round_number) {
    if (round_number <= 1) return 150;
    if (round_number < 10) return 150 + (round_number - 1) * 100;
    float hp = 950.0f;
    for (int i = 10; i <= round_number && i < 30; i++) {
        hp *= 1.1f;
    }
    return (int32_t)hp;
}

void Spawner_BeginRound(int32_t round_number) {
    if (!s_spawnerInitialized) return;
    if (round_number < 1) round_number = 1;

    s_stats.current_round = round_number;
    s_stats.zombies_remaining_in_round = 6 + (round_number - 1) * 4;
    s_stats.total_spawned_in_round = 0;
    s_stats.round_zombie_health = CalculateRoundHealth(round_number);
    s_stats.spawn_interval_sec = (round_number >= 10) ? 0.5f : (1.6f - round_number * 0.1f);
    if (s_stats.spawn_interval_sec < 0.4f) s_stats.spawn_interval_sec = 0.4f;
    s_stats.spawn_timer_sec = 0.1f;

    printf("[BO1 SPAWNER] Onda %d iniciada: %d zumbis, HP=%d.\n",
           round_number, s_stats.zombies_remaining_in_round, s_stats.round_zombie_health);
}

static const BO1SpawnPoint* SelectActiveSpawnPoint(int32_t preferred_zone_id) {
    if (s_pointCount == 0) return nullptr;

    if (preferred_zone_id >= 0) {
        for (uint32_t i = 0; i < s_pointCount; i++) {
            if (s_points[i].zone_id == preferred_zone_id && Zone_IsActive(s_points[i].zone_id)) {
                return &s_points[i];
            }
        }
        return nullptr;
    }

    for (uint32_t attempt = 0; attempt < s_pointCount; attempt++) {
        uint32_t idx = (s_roundRobinIdx + attempt) % s_pointCount;
        if (Zone_IsActive(s_points[idx].zone_id)) {
            s_roundRobinIdx = (idx + 1) % s_pointCount;
            return &s_points[idx];
        }
    }
    return nullptr;
}

gentity_s* Spawner_ForceSpawnZombie(int32_t preferred_zone_id) {
    if (!s_spawnerInitialized) return nullptr;

    BO1EntityStats est = G_GetEntityStats();
    if (est.zombie_count >= MAX_ACTIVE_ZOMBIES_DIR) {
        return nullptr;
    }

    const BO1SpawnPoint* sp = SelectActiveSpawnPoint(preferred_zone_id);
    if (!sp) return nullptr;

    gentity_s* z = G_Spawn(ET_ZOMBIE, "actor_zombie_walker", nullptr);
    if (!z) return nullptr;

    VectorCopy(sp->origin, z->origin);
    z->flags = ENT_FLAG_SOLID | ENT_FLAG_TAKEDAMAGE | ENT_FLAG_ACTIVE_ZONE;
    z->health = s_stats.round_zombie_health > 0 ? s_stats.round_zombie_health : 150;
    z->max_health = z->health;
    z->zone_id = sp->zone_id;
    z->move_speed = 95.0f + (float)(s_stats.current_round * 8);
    if (z->move_speed > 210.0f) z->move_speed = 210.0f;
    z->ai_state = sp->has_barricade ? ZAI_APPROACH_BARRICADE : ZAI_CHASE_PLAYER;
    z->ai_timer = 0.0f;

    float mins[3] = { -16.0f, -16.0f, 0.0f };
    float maxs[3] = {  16.0f,  16.0f, 72.0f };
    G_SetBounds(z, mins, maxs);

    BO1ModelAsset* zmod = Model_Find("xmodel/zombie_walker_synth", nullptr);
    if (zmod) {
        z->model_asset = (void*)zmod;
    }

    s_stats.total_spawned_in_round++;
    s_stats.zombies_alive++;
    Evt_Emit(EVT_ENTITY_SPAWNED, z->number, sp->entity_num, z->zone_id, z->health, 0.0f, "actor_zombie_walker");
    return z;
}

void Spawner_Update(float delta_time, gentity_s* target_player) {
    if (!s_spawnerInitialized || delta_time <= 0.0f) return;

    // Sincronizar automaticamente inicio de nova onda quando GameState avancar de intermissao
    BO1GameSessionState gs = GS_GetSession();
    if (gs.current_state == GS_PLAYING && gs.current_round > 0 && s_stats.current_round != gs.current_round) {
        Spawner_BeginRound(gs.current_round);
    }

    // Verificar derrota do jogador
    if (target_player && (target_player->flags & ENT_FLAG_DEAD) && gs.current_state == GS_PLAYING) {
        GS_SetState(GS_GAME_OVER, "player_downed");
        return;
    }

    // Recontar zumbis vivos e executar máquina de estados de IA
    int32_t alive = 0;
    for (int i = MAX_CLIENTS; i < ENTITYNUM_WORLD; i++) {
        gentity_s* ent = G_GetEntity(i);
        if (!ent || !ent->inuse || ent->eType != ET_ZOMBIE) continue;

        if (ent->flags & ENT_FLAG_DEAD) {
            ent->ai_state = ZAI_DEAD;
            ent->ai_timer += delta_time;
            if (ent->ai_timer > 2.0f) {
                G_FreeEntity(ent);
            }
            continue;
        }

        alive++;
        if (!target_player || !target_player->inuse || (target_player->flags & ENT_FLAG_DEAD)) {
            VectorClear(ent->velocity);
            continue;
        }

        if (ent->ai_state == ZAI_APPROACH_BARRICADE) {
            VectorClear(ent->velocity);
            ent->ai_timer += delta_time;
            if (ent->ai_timer >= 0.35f) {
                ent->ai_state = ZAI_BREACH_BARRICADE;
                ent->ai_timer = 0.0f;
            }
        } else if (ent->ai_state == ZAI_BREACH_BARRICADE) {
            VectorClear(ent->velocity);
            ent->ai_timer += delta_time;
            if (ent->ai_timer >= 0.45f) {
                ent->ai_state = ZAI_CHASE_PLAYER;
                ent->ai_timer = 0.0f;
            }
        }

        if (ent->ai_state == ZAI_CHASE_PLAYER || ent->ai_state == ZAI_ATTACK_PLAYER) {
            vec3_t to_player;
            VectorSubtract(target_player->origin, ent->origin, to_player);
            to_player[2] = 0.0f;
            float dist = VectorLength(to_player);

            if (dist <= 65.0f) {
                ent->ai_state = ZAI_ATTACK_PLAYER;
                if (dist < 34.0f && dist > 0.01f) {
                    // Evitar sobreposicao direta dentro da camera do jogador
                    VectorNormalize(to_player);
                    ent->velocity[0] = -to_player[0] * 40.0f;
                    ent->velocity[1] = -to_player[1] * 40.0f;
                    ent->velocity[2] = 0.0f;
                } else {
                    VectorClear(ent->velocity);
                }
                ent->ai_timer += delta_time;
                if (ent->ai_timer >= 1.0f) {
                    ent->ai_timer = 0.0f;
                    G_Damage(target_player, ent, 50, 0);
                }
            } else {
                ent->ai_state = ZAI_CHASE_PLAYER;
                if (dist > 0.001f) {
                    VectorNormalize(to_player);
                    VectorScale(to_player, ent->move_speed, ent->velocity);
                    ent->angles[1] = atan2f(to_player[1], to_player[0]) * (180.0f / M_PI);
                }
            }
        }
    }
    // Separação suave zumbi-zumbi para evitar colapso de multidões (até 32 inimigos simultâneos)
    gentity_s* active_zombies[MAX_ACTIVE_ZOMBIES_DIR];
    int32_t z_count = 0;
    for (int i = MAX_CLIENTS; i < ENTITYNUM_WORLD && z_count < MAX_ACTIVE_ZOMBIES_DIR; i++) {
        gentity_s* ent = G_GetEntity(i);
        if (ent && ent->inuse && ent->eType == ET_ZOMBIE && !(ent->flags & ENT_FLAG_DEAD)) {
            active_zombies[z_count++] = ent;
        }
    }
    for (int32_t a = 0; a < z_count; a++) {
        for (int32_t b = a + 1; b < z_count; b++) {
            float dx = active_zombies[a]->origin[0] - active_zombies[b]->origin[0];
            float dy = active_zombies[a]->origin[1] - active_zombies[b]->origin[1];
            float dist_sq = dx * dx + dy * dy;
            const float min_sep = 28.0f;
            if (dist_sq < min_sep * min_sep) {
                float dist = sqrtf(dist_sq);
                float nx = (dist > 0.001f) ? (dx / dist) : (((a + b) & 1) ? 0.7071f : -0.7071f);
                float ny = (dist > 0.001f) ? (dy / dist) : (((a * 3 + b) & 1) ? 0.7071f : -0.7071f);
                float push = (min_sep - dist) * 2.5f;
                if (push > 45.0f) push = 45.0f;
                active_zombies[a]->velocity[0] += nx * push;
                active_zombies[a]->velocity[1] += ny * push;
                active_zombies[b]->velocity[0] -= nx * push;
                active_zombies[b]->velocity[1] -= ny * push;
            }
        }
    }
    for (int32_t i = 0; i < z_count; i++) {
        float vx = active_zombies[i]->velocity[0];
        float vy = active_zombies[i]->velocity[1];
        float speed_sq = vx * vx + vy * vy;
        float max_speed = (active_zombies[i]->move_speed > 160.0f) ? active_zombies[i]->move_speed : 160.0f;
        if (speed_sq > max_speed * max_speed) {
            float scale = max_speed / sqrtf(speed_sq);
            active_zombies[i]->velocity[0] *= scale;
            active_zombies[i]->velocity[1] *= scale;
        }
    }
    s_stats.zombies_alive = alive;

    // Spawn progressivo conforme orçamento da onda
    if (s_stats.zombies_remaining_in_round > 0 && alive < MAX_ACTIVE_ZOMBIES_DIR) {
        s_stats.spawn_timer_sec -= delta_time;
        if (s_stats.spawn_timer_sec <= 0.0f) {
            if (Spawner_ForceSpawnZombie(-1) != nullptr) {
                s_stats.zombies_remaining_in_round--;
                s_stats.spawn_timer_sec = s_stats.spawn_interval_sec;
            }
        }
    }

    // Fim de onda automático quando todos foram spawnados e eliminados
    gs = GS_GetSession();
    if (gs.current_state == GS_PLAYING &&
        s_stats.current_round > 0 &&
        s_stats.zombies_remaining_in_round == 0 &&
        s_stats.zombies_alive == 0) {
        GS_BeginRoundIntermission(3.0f);
    }
}

BO1SpawnerStats Spawner_GetStats(void) {
    return s_stats;
}

uint32_t Spawner_GetPointCount(void) {
    return s_pointCount;
}

uint32_t Spawner_GetActivePointCount(void) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < s_pointCount; i++) {
        if (Zone_IsActive(s_points[i].zone_id)) count++;
    }
    return count;
}

uint32_t Spawner_GetPointCountInZone(int32_t zone_id) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < s_pointCount; i++) {
        if (s_points[i].zone_id == zone_id) count++;
    }
    return count;
}
