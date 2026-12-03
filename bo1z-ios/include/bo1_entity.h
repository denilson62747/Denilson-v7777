#pragma once

#include "bo1_types.h"
#include "bo1_ptr32.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Entity & Client System (Fase 7)
// Estruturas reconstruídas com compatibilidade ABI de 32 bits via ArenaPtr<T>
// Sem dependência de arquivos proprietários da Activision.
// ============================================================================

#define MAX_GENTITIES       1024
#define MAX_CLIENTS         4
#define ENTITYNUM_NONE      (-1)
#define ENTITYNUM_WORLD     (MAX_GENTITIES - 1)

// Flags de Entidade
#define ENT_FLAG_SOLID          (1u << 0)
#define ENT_FLAG_TAKEDAMAGE     (1u << 1)
#define ENT_FLAG_INTERACTABLE   (1u << 2)
#define ENT_FLAG_ACTIVE_ZONE    (1u << 3)
#define ENT_FLAG_DEAD           (1u << 4)
#define ENT_FLAG_DOOR_OPEN      (1u << 5)

// Bitmask de Perks (independente)
#define PERK_JUGGERNOG          (1u << 0)
#define PERK_SPEED_COLA         (1u << 1)
#define PERK_QUICK_REVIVE       (1u << 2)
#define PERK_DOUBLE_TAP         (1u << 3)

typedef enum {
    ET_FREE = 0,
    ET_PLAYER = 1,
    ET_ZOMBIE = 2,
    ET_BARRICADE = 3,
    ET_DOOR_TRIGGER = 4,
    ET_WEAPON_PICKUP = 5,
    ET_PERK_MACHINE = 6,
    ET_SPAWNER = 7,
    ET_PROJECTILE = 8,
    ET_WORLD_PROP = 9,
    ET_COUNT = 10
} BO1EntityType;

typedef enum {
    TEAM_NONE = 0,
    TEAM_ALLIES = 1,
    TEAM_ZOMBIES = 2,
    TEAM_NEUTRAL = 3
} BO1Team;

#pragma pack(push, 4)

struct gentity_s;

// gclient_s: Estado completo do jogador conectado e inventário de armas
struct gclient_s {
    playerState_s ps;                    // 84 bytes (0x00)
    int32_t ping;                        // 4 bytes  (0x54)
    int32_t score;                       // 4 bytes  (0x58)
    int32_t total_score;                 // 4 bytes  (0x5C)
    int32_t kills;                       // 4 bytes  (0x60)
    int32_t headshots;                   // 4 bytes  (0x64)
    int32_t downs;                       // 4 bytes  (0x68)
    int32_t revives;                     // 4 bytes  (0x6C)
    uint32_t perks_bitmask;              // 4 bytes  (0x70)
    int32_t active_weapon_slot;          // 4 bytes  (0x74)
    int32_t weapon_ids[4];               // 16 bytes (0x78)
    int32_t clip_ammo[4];                // 16 bytes (0x88)
    int32_t reserve_ammo[4];             // 16 bytes (0x98)
    float reload_timer;                  // 4 bytes  (0xA8)
    int32_t is_reloading;                // 4 bytes  (0xAC)
    float fire_cooldown;                 // 4 bytes  (0xB0)
    uint32_t buttons_prev;               // 4 bytes  (0xB4)
    int32_t connected;                   // 4 bytes  (0xB8)
    ArenaPtr<gentity_s> self_ent;        // 4 bytes  (0xBC)
};

// gentity_s: Entidade de jogo alocada na Arena Hunk
struct gentity_s {
    int32_t number;                      // 4 bytes  (0x00)
    uint32_t eType;                      // 4 bytes  (0x04)
    uint32_t flags;                      // 4 bytes  (0x08)
    int32_t inuse;                       // 4 bytes  (0x0C)
    float origin[3];                     // 12 bytes (0x10)
    float angles[3];                     // 12 bytes (0x1C)
    float mins[3];                       // 12 bytes (0x28)
    float maxs[3];                       // 12 bytes (0x34)
    float velocity[3];                   // 12 bytes (0x40)
    int32_t health;                      // 4 bytes  (0x4C)
    int32_t max_health;                  // 4 bytes  (0x50)
    int32_t team;                        // 4 bytes  (0x54)
    int32_t zone_id;                     // 4 bytes  (0x58)
    int32_t cost;                        // 4 bytes  (0x5C)
    int32_t ai_state;                    // 4 bytes  (0x60)
    float ai_timer;                      // 4 bytes  (0x64)
    float move_speed;                    // 4 bytes  (0x68)
    int32_t target_ent;                  // 4 bytes  (0x6C)
    int32_t next_think;                  // 4 bytes  (0x70)
    ArenaPtr<gclient_s> client;          // 4 bytes  (0x74)
    ArenaPtr<gentity_s> parent;          // 4 bytes  (0x78)
    ArenaPtr<const char> classname;      // 4 bytes  (0x7C)
    ArenaPtr<const char> targetname;     // 4 bytes  (0x80)
    ArenaPtr<void> model_asset;          // 4 bytes  (0x84)
};

#pragma pack(pop)

// Garantias rígidas de ABI 32-bit em ARM64 (LP64)
static_assert(sizeof(playerState_s) == 0x54, "playerState_s deve ter exatamente 84 bytes (0x54)");
static_assert(sizeof(gclient_s) == 0xC0, "gclient_s deve ter exatamente 192 bytes (0xC0)");
static_assert(sizeof(gentity_s) == 0x88, "gentity_s deve ter exatamente 136 bytes (0x88)");
static_assert(offsetof(gentity_s, client) == 0x74, "offsetof(gentity_s, client) deve ser 0x74");
static_assert(offsetof(gentity_s, parent) == 0x78, "offsetof(gentity_s, parent) deve ser 0x78");

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int hit;
    int entity_num;
    float fraction;
    float hit_pos[3];
    float hit_normal[3];
} BO1TraceResult;

typedef struct {
    uint32_t active_count;
    uint32_t zombie_count;
    uint32_t player_count;
    uint32_t interactive_count;
    uint32_t total_spawned;
    uint32_t total_freed;
} BO1EntityStats;

// Inicialização e encerramento do pool de entidades dentro do Hunk
int  G_InitEntities(void);
void G_ResetEntitiesForZoneUnload(void);
void G_ShutdownEntities(void);
uint32_t G_ValidateArenaReferences(void);

// Alocação e liberação de entidades / clientes
gentity_s* G_Spawn(BO1EntityType type, const char* classname, const char* targetname);
void       G_FreeEntity(gentity_s* ent);
gentity_s* G_GetEntity(int ent_num);
gclient_s* G_GetClient(int client_num);
gentity_s* G_BindPlayerClient(int client_num, const float spawn_origin[3]);

// Buscas e utilitários espaciais
gentity_s* G_FindByTargetname(const char* targetname);
gentity_s* G_FindNearestByType(BO1EntityType type, const float origin[3], float max_dist);
void       G_SetBounds(gentity_s* ent, const float mins[3], const float maxs[3]);
int        G_TraceEntities(const float start[3], const float dir[3], float max_dist, int ignore_ent, BO1TraceResult* out_trace);

// Dano e tick de entidades
int  G_Damage(gentity_s* target, gentity_s* attacker, int damage, int hit_zone);
void G_RunEntities(float delta_time, int server_time_ms);
BO1EntityStats G_GetEntityStats(void);

#ifdef __cplusplus
}
#endif
