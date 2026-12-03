#pragma once

#include "bo1_entity.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Enemy Spawner & Zombie AI Director (Fase 7)
// Spawning condicionado a zonas ativas e máquina de estados IA por entidade
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_SPAWN_POINTS       64
#define MAX_ACTIVE_ZOMBIES_DIR 32

typedef enum {
    ZAI_IDLE = 0,
    ZAI_SPAWNING = 1,
    ZAI_APPROACH_BARRICADE = 2,
    ZAI_BREACH_BARRICADE = 3,
    ZAI_CHASE_PLAYER = 4,
    ZAI_ATTACK_PLAYER = 5,
    ZAI_DEAD = 6
} BO1ZombieAIState;

typedef struct {
    int32_t spawner_id;
    int32_t zone_id;
    float origin[3];
    int32_t has_barricade;
    int32_t barricade_health;
    int32_t entity_num;
    float cooldown_sec;
} BO1SpawnPoint;

typedef struct {
    int32_t current_round;
    int32_t zombies_remaining_in_round;
    int32_t zombies_alive;
    int32_t total_spawned_in_round;
    int32_t round_zombie_health;
    float spawn_timer_sec;
    float spawn_interval_sec;
} BO1SpawnerStats;

void Spawner_Init(void);
void Spawner_Shutdown(void);

int  Spawner_RegisterPoint(int32_t zone_id, const float origin[3], int32_t has_barricade);
void Spawner_BeginRound(int32_t round_number);
gentity_s* Spawner_ForceSpawnZombie(int32_t preferred_zone_id);
void Spawner_Update(float delta_time, gentity_s* target_player);

BO1SpawnerStats Spawner_GetStats(void);
uint32_t Spawner_GetPointCount(void);
uint32_t Spawner_GetActivePointCount(void);
uint32_t Spawner_GetPointCountInZone(int32_t zone_id);
const char* Spawner_AIStateName(int32_t ai_state);

#ifdef __cplusplus
}
#endif
