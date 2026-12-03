#include "gameplay_fps.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static GameState s_gameState;
static Zombie s_zombies[MAX_ZOMBIES_ACTIVE];
static int s_gameplayInitialized = 0;

int Gameplay_Init(void) {
    memset(&s_gameState, 0, sizeof(s_gameState));
    memset(s_zombies, 0, sizeof(s_zombies));

    s_gameState.player_health = 100;
    s_gameState.player_max_health = 100;
    s_gameState.score = 0;
    s_gameState.wave_number = 1;
    s_gameState.zombies_remaining_to_spawn = 6;
    s_gameState.zombies_alive = 0;
    s_gameState.wave_delay_timer = 0.0f;
    s_gameState.current_weapon_idx = 0;

    // Inicializar armas originais independentes
    // 0: Pistol (M1911-style)
    s_gameState.weapons[0] = { WEAPON_PISTOL, "Bunker Pistol", 25, 8, 32, 8, 3.0f, 1.5f, 0.0f };
    // 1: SMG (MP40-style)
    s_gameState.weapons[1] = { WEAPON_SMG, "Trench SMG", 20, 32, 128, 32, 10.0f, 2.2f, 0.0f };
    // 2: Shotgun (Double-Barrel)
    s_gameState.weapons[2] = { WEAPON_SHOTGUN, "Breach Shotgun", 90, 2, 20, 2, 1.2f, 2.8f, 0.0f };
    // 3: Rifle (Assault)
    s_gameState.weapons[3] = { WEAPON_RIFLE, "Sturmgewehr", 35, 30, 120, 30, 7.5f, 2.5f, 0.0f };

    s_gameplayInitialized = 1;
    printf("[GAMEPLAY] Sistema FPS & Zumbis inicializado para o Bunker 51.\n");
    return 1;
}

void Gameplay_FireWeapon(void) {
    if (!s_gameplayInitialized) return;
    Weapon& w = s_gameState.weapons[s_gameState.current_weapon_idx];

    if (w.fire_timer > 0.0f) return; // Cooldown de tiro
    if (w.ammo_mag <= 0) {
        Gameplay_ReloadWeapon();
        return;
    }

    w.ammo_mag--;
    w.fire_timer = 1.0f / w.fire_rate;

    // Lógica de acerto (Hitscan simplificado contra zumbis ativos)
    FirstPersonCamera* cam = DemoWorld_GetCamera();
    for (int i = 0; i < MAX_ZOMBIES_ACTIVE; i++) {
        if (!s_zombies[i].is_active) continue;

        // Distância até o zumbi
        float dx = s_zombies[i].position.x - cam->position.x;
        float dy = s_zombies[i].position.y - cam->position.y;
        float dist = sqrtf(dx * dx + dy * dy);

        if (dist < 350.0f) { // Alcance de tiro
            s_zombies[i].health -= w.damage;
            s_gameState.score += 10; // Pontuação por tiro acertado

            if (s_zombies[i].health <= 0.0f) {
                s_zombies[i].is_active = 0;
                s_gameState.zombies_alive--;
                s_gameState.score += 100; // Pontuação por eliminação
                printf("[GAMEPLAY] Zumbi %d eliminado! Pontuacao: %d\n", i, s_gameState.score);
            }
            break; // Atingiu o primeiro no raio
        }
    }
}

void Gameplay_ReloadWeapon(void) {
    if (!s_gameplayInitialized) return;
    Weapon& w = s_gameState.weapons[s_gameState.current_weapon_idx];
    if (w.ammo_reserve <= 0 || w.ammo_mag == w.mag_capacity) return;

    int needed = w.mag_capacity - w.ammo_mag;
    if (w.ammo_reserve >= needed) {
        w.ammo_reserve -= needed;
        w.ammo_mag += needed;
    } else {
        w.ammo_mag += w.ammo_reserve;
        w.ammo_reserve = 0;
    }
    printf("[GAMEPLAY] Recarregando arma \"%s\". Munição no pente: %d/%d\n", w.name, w.ammo_mag, w.mag_capacity);
}

void Gameplay_SwitchWeapon(int weapon_idx) {
    if (weapon_idx >= 0 && weapon_idx < MAX_WEAPONS) {
        s_gameState.current_weapon_idx = weapon_idx;
        printf("[GAMEPLAY] Arma trocada para: %s\n", s_gameState.weapons[weapon_idx].name);
    }
}

static void SpawnZombie(void) {
    for (int i = 0; i < MAX_ZOMBIES_ACTIVE; i++) {
        if (!s_zombies[i].is_active) {
            s_zombies[i].id = i;
            // Spawnar em posições aleatórias ao redor do mapa (perímetro do bunker)
            float angle = (float)(rand() % 360) * (float)(3.14159265358979323846 / 180.0);
            s_zombies[i].position.x = cosf(angle) * 450.0f;
            s_zombies[i].position.y = sinf(angle) * 450.0f;
            s_zombies[i].position.z = 0.0f;

            s_zombies[i].max_health = 50.0f + (s_gameState.wave_number - 1) * 25.0f;
            s_zombies[i].health = s_zombies[i].max_health;
            s_zombies[i].speed = 90.0f + (s_gameState.wave_number - 1) * 10.0f;
            s_zombies[i].attack_range = 45.0f;
            s_zombies[i].attack_cooldown = 1.2f;
            s_zombies[i].attack_timer = 0.0f;
            s_zombies[i].is_active = 1;

            s_gameState.zombies_alive++;
            s_gameState.zombies_remaining_to_spawn--;
            break;
        }
    }
}

void Gameplay_Update(float delta_time, const usercmd_s* cmd, int is_firing) {
    if (!s_gameplayInitialized) return;

    // 1. Atualizar cooldowns de armas
    for (int i = 0; i < MAX_WEAPONS; i++) {
        if (s_gameState.weapons[i].fire_timer > 0.0f) {
            s_gameState.weapons[i].fire_timer -= delta_time;
        }
    }

    if (is_firing) {
        Gameplay_FireWeapon();
    }

    // 2. Sistema de Ondas e Spawning
    if (s_gameState.zombies_remaining_to_spawn > 0) {
        s_gameState.wave_delay_timer += delta_time;
        if (s_gameState.wave_delay_timer >= 1.5f) { // Spawna 1 zumbi a cada 1.5s
            SpawnZombie();
            s_gameState.wave_delay_timer = 0.0f;
        }
    } else if (s_gameState.zombies_alive <= 0 && s_gameState.zombies_remaining_to_spawn <= 0) {
        // Fim da onda atual, iniciar próxima onda progressiva
        s_gameState.wave_number++;
        s_gameState.zombies_remaining_to_spawn = 4 + s_gameState.wave_number * 3;
        printf("[GAMEPLAY] === ONDA %d INICIADA! Zumbis nesta onda: %d ===\n",
               s_gameState.wave_number, s_gameState.zombies_remaining_to_spawn);
    }

    // 3. IA de Perseguição e Ataque dos Zumbis
    FirstPersonCamera* cam = DemoWorld_GetCamera();
    for (int i = 0; i < MAX_ZOMBIES_ACTIVE; i++) {
        if (!s_zombies[i].is_active) continue;

        // Vetor na direção do jogador
        float dx = cam->position.x - s_zombies[i].position.x;
        float dy = cam->position.y - s_zombies[i].position.y;
        float dist = sqrtf(dx * dx + dy * dy);

        if (dist > 1.0f) {
            float nx = dx / dist;
            float ny = dy / dist;

            // Movimentação em direção ao jogador
            s_zombies[i].position.x += nx * s_zombies[i].speed * delta_time;
            s_zombies[i].position.y += ny * s_zombies[i].speed * delta_time;
        }

        // Ataque ao jogador se estiver no alcance
        if (dist <= s_zombies[i].attack_range) {
            if (s_zombies[i].attack_timer <= 0.0f) {
                s_gameState.player_health -= 15; // Dano do zumbi
                s_zombies[i].attack_timer = s_zombies[i].attack_cooldown;
                printf("[GAMEPLAY] Zumbi atacou o jogador! Vida restante: %d/%d\n",
                       s_gameState.player_health, s_gameState.player_max_health);

                if (s_gameState.player_health <= 0) {
                    printf("[GAMEPLAY] === GAME OVER! O jogador foi derrotado na Onda %d ===\n", s_gameState.wave_number);
                    s_gameState.player_health = s_gameState.player_max_health; // Reset de teste
                }
            }
        }

        if (s_zombies[i].attack_timer > 0.0f) {
            s_zombies[i].attack_timer -= delta_time;
        }
    }
}

void Gameplay_Shutdown(void) {
    s_gameplayInitialized = 0;
    printf("[GAMEPLAY] Sistema FPS encerrado.\n");
}

const GameState* Gameplay_GetState(void) {
    return &s_gameState;
}

const Zombie* Gameplay_GetZombies(uint32_t* out_count) {
    if (out_count) {
        uint32_t count = 0;
        for (int i = 0; i < MAX_ZOMBIES_ACTIVE; i++) {
            if (s_zombies[i].is_active) count++;
        }
        *out_count = count;
    }
    return s_zombies;
}
