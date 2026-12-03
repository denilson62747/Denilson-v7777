#pragma once

#include "bo1_entity.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Integrated Player & Weapons Controller (Fases 7-9)
// Integração direta com gentity_s, gclient_s, raycast, colisões e HUD completo
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

#define PW_MAX_WEAPONS 4

// Bitmasks de botões compatíveis com usercmd_s.buttons
#define BTN_ATTACK      (1u << 0)
#define BTN_RELOAD      (1u << 1)
#define BTN_ACTIVATE    (1u << 2)
#define BTN_SWITCH_WPN  (1u << 3)
#define BTN_PAUSE       (1u << 4)

typedef struct {
    int32_t id;
    char name[32];
    int32_t damage;
    int32_t mag_capacity;
    int32_t default_reserve;
    float fire_interval_sec;
    float reload_duration_sec;
    float range_units;
    int32_t pellets;
} BO1WeaponDef;

typedef struct {
    int32_t player_ent_num;
    int32_t health;
    int32_t max_health;
    int32_t score;
    int32_t kills;
    int32_t active_slot;
    char active_weapon_name[32];
    int32_t clip_ammo;
    int32_t reserve_ammo;
    int32_t is_reloading;
    float origin[3];
    float yaw_deg;
    int32_t current_round;
    int32_t zombies_alive;
    int32_t zombies_remaining;
    int32_t game_over;
    int32_t paused;
    int32_t hitmarker_active;
    float damage_flash;
    int32_t interact_cost;
    char interact_prompt[64];
} BO1PlayerHUDState;

void PW_Init(void);
void PW_Shutdown(void);

gentity_s* PW_SpawnPlayer(const float origin[3]);
gentity_s* PW_GetPlayerEntity(void);
const BO1WeaponDef* PW_GetWeaponDef(int32_t weapon_id);

void PW_ApplyInput(const usercmd_s* cmd, float delta_time);
int  PW_FireActiveWeapon(const float aim_dir[3]);
int  PW_StartReload(void);
int  PW_SwitchWeapon(int32_t slot);
int  PW_TryInteractNearest(void);

BO1PlayerHUDState PW_GetHUDState(void);

#ifdef __cplusplus
}
#endif
