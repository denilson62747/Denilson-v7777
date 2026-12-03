#pragma once

#include "demo_world.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// Bunker 51 — Gameplay FPS & Zombie Survival Subsystem (Fase 5B)
// Sistema de Armas, IA de Zumbis, Ondas Progressivas, Pontuação e HUD
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_ZOMBIES_ACTIVE 32
#define MAX_WEAPONS 4

typedef enum {
    WEAPON_PISTOL = 0,
    WEAPON_SMG = 1,
    WEAPON_SHOTGUN = 2,
    WEAPON_RIFLE = 3
} WeaponType;

typedef struct {
    WeaponType type;
    char name[32];
    int damage;
    int ammo_mag;
    int ammo_reserve;
    int mag_capacity;
    float fire_rate; // tiros por segundo
    float reload_time;
    float fire_timer;
} Weapon;

typedef struct {
    int id;
    DemoVector3 position;
    float health;
    float max_health;
    float speed;
    float attack_range;
    float attack_cooldown;
    float attack_timer;
    int is_active;
} Zombie;

typedef struct {
    int wave_number;
    int zombies_remaining_to_spawn;
    int zombies_alive;
    float wave_delay_timer;
    int score;
    int player_health;
    int player_max_health;
    Weapon weapons[MAX_WEAPONS];
    int current_weapon_idx;
} GameState;

// Ciclo de vida do Gameplay
int  Gameplay_Init(void);
void Gameplay_Update(float delta_time, const usercmd_s* cmd, int is_firing);
void Gameplay_Shutdown(void);

// Ações do Jogador
void Gameplay_FireWeapon(void);
void Gameplay_ReloadWeapon(void);
void Gameplay_SwitchWeapon(int weapon_idx);

// Consultas de Estado para HUD e Render
const GameState* Gameplay_GetState(void);
const Zombie* Gameplay_GetZombies(uint32_t* out_count);

#ifdef __cplusplus
}
#endif
