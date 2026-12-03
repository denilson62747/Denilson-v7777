#pragma once

#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Integrated Spatial Audio & Visual Effects (Fase 9)
// Sintetizador PCM procedural (zero arquivos proprietarios) + Particulas Metal 3
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

#define BO1_SFX_SAMPLE_RATE 22050
#define BO1_MAX_AUDIO_QUEUE 32
#define BO1_MAX_VFX_PARTICLES 64

typedef enum {
    SFX_NONE = 0,
    SFX_WEAPON_FIRE = 1,
    SFX_WEAPON_RELOAD = 2,
    SFX_HITMARKER = 3,
    SFX_ZOMBIE_HIT = 4,
    SFX_ZOMBIE_DEATH = 5,
    SFX_DOOR_OPEN = 6,
    SFX_ROUND_START = 7,
    SFX_PLAYER_HURT = 8,
    SFX_COUNT = 9
} BO1SoundId;

typedef enum {
    VFX_MUZZLE_FLASH = 1,
    VFX_TRACER_SPARK = 2,
    VFX_ZOMBIE_BLOOD = 3,
    VFX_DOOR_DUST = 4
} BO1VFXType;

typedef struct {
    BO1SoundId sound_id;
    float gain;
    float pan;          // -1.0 (esquerda) .. +1.0 (direita)
    float distance;
} BO1AudioEvent;

typedef struct {
    int active;
    BO1VFXType type;
    float pos[3];
    float vel[3];
    float size;
    uint32_t color_rgba;
    float life_remaining;
    float max_life;
} BO1VFXParticle;

typedef struct {
    int initialized;
    uint32_t audio_events_emitted;
    uint32_t vfx_spawned;
    uint32_t active_particles;
    float muzzle_flash_intensity;
    float hitmarker_timer;
    float damage_flash_timer;
    float weapon_recoil_kick;
    float weapon_bob_x;
    float weapon_bob_y;
} BO1AudioVFXStatus;

int  AudioVFX_Init(void);
void AudioVFX_Shutdown(void);
void AudioVFX_Update(float delta_time, int is_moving);

// Disparo manual ou via barramento de eventos
void AudioVFX_TriggerSound(BO1SoundId id, const float world_pos[3]);
void AudioVFX_SpawnParticle(BO1VFXType type, const float pos[3], const float vel[3],
                            float size, uint32_t rgba, float life_sec);
void AudioVFX_NotifyImpact(const float impact_pos[3], int is_entity_hit);

// Consumo pela camada CoreAudio/AVAudioEngine no iOS e renderizador Metal 3
int  AudioVFX_PollAudioEvent(BO1AudioEvent* out_evt);
const int16_t* AudioVFX_GetSoundPCM(BO1SoundId id, uint32_t* out_sample_count);
const BO1VFXParticle* AudioVFX_GetParticles(uint32_t* out_max_slots);
BO1AudioVFXStatus AudioVFX_GetStatus(void);

#ifdef __cplusplus
}
#endif
