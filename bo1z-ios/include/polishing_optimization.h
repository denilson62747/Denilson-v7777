#pragma once

#include "gameplay_fps.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// Bunker 51 — Polimento, Otimização e Estabilidade (Fase 6)
// Animações Procedurais, Áudio Espacial, Efeitos Visuais e Estabilidade A16
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float bob_offset_x;
    float bob_offset_y;
    float recoil_pitch;
    float reload_anim_progress;
    int is_reloading;
} WeaponAnimState;

typedef struct {
    float walk_cycle;
    float arm_swing;
    int is_ragdoll;
} ZombieAnimState;

typedef struct {
    float x, y, z;
    float intensity;
    float life_timer;
    int active;
} VisualEffect;

// Subsistema de Polimento e Animação
int  Polishing_Init(void);
void Polishing_Update(float delta_time, const usercmd_s* cmd, int firing);
void Polishing_Shutdown(void);

// Animações e Áudio
WeaponAnimState* Polishing_GetWeaponAnim(void);
void Polishing_TriggerSpatialAudio(const char* sound_name, float distance);
void Polishing_SpawnMuzzleFlash(void);

// Estresse de Desempenho A16 (20+ zumbis simultâneos)
int  Polishing_RunStressTest(int target_zombies, float duration_seconds);

#ifdef __cplusplus
}
#endif
