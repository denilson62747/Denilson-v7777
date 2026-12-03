#include "bo1_audio_vfx.h"
#include "bo1_events.h"
#include "bo1_entity.h"
#include "bo1_player_weapons.h"
#include "bo1_math.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MAX_PCM_SAMPLES 4410 // 200ms @ 22050 Hz

static int16_t s_pcmBanks[SFX_COUNT][MAX_PCM_SAMPLES];
static uint32_t s_pcmLengths[SFX_COUNT];

static BO1AudioEvent s_audioQueue[BO1_MAX_AUDIO_QUEUE];
static uint32_t s_audioHead = 0;
static uint32_t s_audioTail = 0;
static uint32_t s_audioCount = 0;

static BO1VFXParticle s_particles[BO1_MAX_VFX_PARTICLES];
static BO1AudioVFXStatus s_status;
static float s_walkPhase = 0.0f;
static int s_audioEventSubId = -1;

static uint32_t SynthRand(uint32_t* state) {
    *state = (*state * 1664525u) + 1013904223u;
    return *state;
}

static void SynthesizeBank(BO1SoundId id) {
    uint32_t seed = 0x9E3779B9u ^ (uint32_t)id;
    uint32_t len = 2205; // 100ms padrão
    if (id == SFX_HITMARKER) len = 880;       // 40ms
    else if (id == SFX_ROUND_START) len = 4410; // 200ms
    else if (id == SFX_ZOMBIE_DEATH) len = 3600;
    else if (id == SFX_DOOR_OPEN) len = 3300;
    s_pcmLengths[id] = len;

    for (uint32_t i = 0; i < len; i++) {
        float t = (float)i / (float)BO1_SFX_SAMPLE_RATE;
        float norm = (float)i / (float)len;
        float env = (1.0f - norm) * (1.0f - norm);
        float sample = 0.0f;
        float noise = ((float)(SynthRand(&seed) & 0xFFFFu) / 32768.0f) - 1.0f;

        switch (id) {
            case SFX_WEAPON_FIRE:
                sample = (noise * 0.7f + sinf(2.0f * M_PI * 160.0f * (1.0f - norm * 0.6f) * t) * 0.6f) * expf(-t * 28.0f);
                break;
            case SFX_WEAPON_RELOAD:
                sample = sinf(2.0f * M_PI * (norm < 0.5f ? 900.0f : 1350.0f) * t) *
                         ((norm < 0.2f || (norm > 0.5f && norm < 0.7f)) ? 0.5f : 0.05f);
                break;
            case SFX_HITMARKER:
                sample = sinf(2.0f * M_PI * 1850.0f * t) * env * 0.6f;
                break;
            case SFX_ZOMBIE_HIT:
                sample = (noise * 0.4f + sinf(2.0f * M_PI * 120.0f * t) * 0.5f) * env;
                break;
            case SFX_ZOMBIE_DEATH:
                sample = (sinf(2.0f * M_PI * (140.0f - 70.0f * norm) * t) * 0.6f + noise * 0.2f) * env;
                break;
            case SFX_DOOR_OPEN:
                sample = (sinf(2.0f * M_PI * 440.0f * t) + 0.5f * sinf(2.0f * M_PI * 660.0f * t)) * env * 0.45f;
                break;
            case SFX_ROUND_START:
                sample = (sinf(2.0f * M_PI * 220.0f * t) + 0.5f * sinf(2.0f * M_PI * 330.0f * t)) * env * 0.5f;
                break;
            case SFX_PLAYER_HURT:
                sample = sinf(2.0f * M_PI * 75.0f * t) * env * 0.8f;
                break;
            default:
                sample = 0.0f;
                break;
        }

        if (sample > 1.0f) sample = 1.0f;
        if (sample < -1.0f) sample = -1.0f;
        s_pcmBanks[id][i] = (int16_t)(sample * 28000.0f);
    }
}

static void OnEngineEvent(const BO1Event* evt, void* user_data) {
    (void)user_data;
    if (!evt || !s_status.initialized) return;

    gentity_s* ent = (evt->entity_id >= 0 && evt->entity_id < MAX_GENTITIES) ? G_GetEntity(evt->entity_id) : nullptr;
    const float* pos = ent ? ent->origin : nullptr;

    switch (evt->type) {
        case EVT_WEAPON_FIRED: {
            AudioVFX_TriggerSound(SFX_WEAPON_FIRE, pos);
            s_status.muzzle_flash_intensity = 1.0f;
            s_status.weapon_recoil_kick = 1.0f;
            if (ent) {
                float yaw_rad = ent->angles[1] * (M_PI / 180.0f);
                float fx = cosf(yaw_rad), fy = sinf(yaw_rad);
                float mpos[3] = { ent->origin[0] + fx * 28.0f, ent->origin[1] + fy * 28.0f, ent->origin[2] + 52.0f };
                float mvel[3] = { fx * 30.0f, fy * 30.0f, 8.0f };
                AudioVFX_SpawnParticle(VFX_MUZZLE_FLASH, mpos, mvel, 5.5f, 0xFF44CCFF, 0.09f);
            }
            break;
        }
        case EVT_WEAPON_RELOADED:
            AudioVFX_TriggerSound(SFX_WEAPON_RELOAD, pos);
            break;
        case EVT_ENTITY_DAMAGED:
            if (ent && ent->eType == ET_PLAYER) {
                AudioVFX_TriggerSound(SFX_PLAYER_HURT, pos);
                s_status.damage_flash_timer = 0.35f;
            } else if (ent && ent->eType == ET_ZOMBIE) {
                AudioVFX_TriggerSound(SFX_ZOMBIE_HIT, pos);
                AudioVFX_TriggerSound(SFX_HITMARKER, nullptr);
                s_status.hitmarker_timer = 0.16f;
                float bpos[3] = { ent->origin[0], ent->origin[1], ent->origin[2] + 44.0f };
                float bvel[3] = { 0.0f, 0.0f, 35.0f };
                AudioVFX_SpawnParticle(VFX_ZOMBIE_BLOOD, bpos, bvel, 4.5f, 0xFF2222DD, 0.28f);
            }
            break;
        case EVT_ENTITY_KILLED:
            if (ent && ent->eType == ET_ZOMBIE) {
                AudioVFX_TriggerSound(SFX_ZOMBIE_DEATH, pos);
            }
            break;
        case EVT_DOOR_OPENED:
            AudioVFX_TriggerSound(SFX_DOOR_OPEN, pos);
            if (ent) {
                float dvel[3] = { 0.0f, 0.0f, 24.0f };
                AudioVFX_SpawnParticle(VFX_DOOR_DUST, ent->origin, dvel, 10.0f, 0xFFAA9977, 0.45f);
            }
            break;
        case EVT_ROUND_STARTED:
            AudioVFX_TriggerSound(SFX_ROUND_START, nullptr);
            break;
        default:
            break;
    }
}

int AudioVFX_Init(void) {
    if (s_audioEventSubId >= 0) {
        Evt_Unsubscribe(s_audioEventSubId);
        s_audioEventSubId = -1;
    }
    memset(&s_status, 0, sizeof(s_status));
    memset(s_audioQueue, 0, sizeof(s_audioQueue));
    memset(s_particles, 0, sizeof(s_particles));
    s_audioHead = s_audioTail = s_audioCount = 0;
    s_walkPhase = 0.0f;

    for (int id = 1; id < SFX_COUNT; id++) {
        SynthesizeBank((BO1SoundId)id);
    }

    s_status.initialized = 1;
    s_audioEventSubId = Evt_Subscribe(EVT_NONE, OnEngineEvent, nullptr);
    printf("[BO1 AUDIO/VFX] Subsistema de audio espacial (22.05kHz PCM) e particulas Metal 3 inicializado.\n");
    return 1;
}

void AudioVFX_Shutdown(void) {
    if (s_audioEventSubId >= 0) {
        Evt_Unsubscribe(s_audioEventSubId);
        s_audioEventSubId = -1;
    }
    s_status.initialized = 0;
    s_audioCount = 0;
    s_audioHead = 0;
    s_audioTail = 0;
    memset(s_particles, 0, sizeof(s_particles));
}

void AudioVFX_TriggerSound(BO1SoundId id, const float world_pos[3]) {
    if (!s_status.initialized || id <= SFX_NONE || id >= SFX_COUNT) return;

    float gain = 1.0f;
    float pan = 0.0f;
    float dist = 0.0f;

    gentity_s* player = PW_GetPlayerEntity();
    if (world_pos && player) {
        float dx = world_pos[0] - player->origin[0];
        float dy = world_pos[1] - player->origin[1];
        dist = sqrtf(dx * dx + dy * dy);
        gain = 1.0f / (1.0f + dist * 0.0025f);
        if (gain < 0.05f) gain = 0.05f;
        if (dist > 1.0f) {
            float yaw = player->angles[1] * (M_PI / 180.0f);
            float rx = sinf(yaw), ry = -cosf(yaw);
            pan = (dx * rx + dy * ry) / dist;
            if (pan < -1.0f) pan = -1.0f;
            if (pan > 1.0f) pan = 1.0f;
        }
    }

    if (s_audioCount >= BO1_MAX_AUDIO_QUEUE) {
        s_audioHead = (s_audioHead + 1) % BO1_MAX_AUDIO_QUEUE;
        s_audioCount--;
    }

    BO1AudioEvent* evt = &s_audioQueue[s_audioTail];
    evt->sound_id = id;
    evt->gain = gain;
    evt->pan = pan;
    evt->distance = dist;

    s_audioTail = (s_audioTail + 1) % BO1_MAX_AUDIO_QUEUE;
    s_audioCount++;
    s_status.audio_events_emitted++;
}

void AudioVFX_SpawnParticle(BO1VFXType type, const float pos[3], const float vel[3],
                            float size, uint32_t rgba, float life_sec) {
    if (!s_status.initialized || !pos) return;

    int slot = -1;
    for (int i = 0; i < BO1_MAX_VFX_PARTICLES; i++) {
        if (!s_particles[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) slot = 0;

    BO1VFXParticle* p = &s_particles[slot];
    p->active = 1;
    p->type = type;
    VectorCopy(pos, p->pos);
    if (vel) VectorCopy(vel, p->vel);
    else VectorClear(p->vel);
    p->size = size > 0.5f ? size : 3.0f;
    p->color_rgba = rgba;
    p->life_remaining = life_sec > 0.02f ? life_sec : 0.1f;
    p->max_life = p->life_remaining;
    s_status.vfx_spawned++;

    uint32_t alive = 0;
    for (int i = 0; i < BO1_MAX_VFX_PARTICLES; i++) {
        if (s_particles[i].active) alive++;
    }
    s_status.active_particles = alive;
}

void AudioVFX_NotifyImpact(const float impact_pos[3], int is_entity_hit) {
    if (!impact_pos) return;
    if (is_entity_hit) {
        s_status.hitmarker_timer = 0.16f;
    }
    float vel[3] = { 0.0f, 0.0f, 45.0f };
    AudioVFX_SpawnParticle(
        is_entity_hit ? VFX_ZOMBIE_BLOOD : VFX_TRACER_SPARK,
        impact_pos, vel,
        is_entity_hit ? 4.5f : 3.0f,
        is_entity_hit ? 0xFF2222EE : 0xFF66EEFF,
        is_entity_hit ? 0.25f : 0.16f);
}

void AudioVFX_Update(float delta_time, int is_moving) {
    if (!s_status.initialized || delta_time <= 0.0f) return;

    if (s_status.muzzle_flash_intensity > 0.0f) {
        s_status.muzzle_flash_intensity -= delta_time * 12.0f;
        if (s_status.muzzle_flash_intensity < 0.0f) s_status.muzzle_flash_intensity = 0.0f;
    }
    if (s_status.hitmarker_timer > 0.0f) {
        s_status.hitmarker_timer -= delta_time;
        if (s_status.hitmarker_timer < 0.0f) s_status.hitmarker_timer = 0.0f;
    }
    if (s_status.damage_flash_timer > 0.0f) {
        s_status.damage_flash_timer -= delta_time;
        if (s_status.damage_flash_timer < 0.0f) s_status.damage_flash_timer = 0.0f;
    }
    if (s_status.weapon_recoil_kick > 0.0f) {
        s_status.weapon_recoil_kick -= delta_time * 7.5f;
        if (s_status.weapon_recoil_kick < 0.0f) s_status.weapon_recoil_kick = 0.0f;
    }

    if (is_moving) {
        s_walkPhase += delta_time * 10.0f;
        s_status.weapon_bob_x = cosf(s_walkPhase) * 1.4f;
        s_status.weapon_bob_y = fabsf(sinf(s_walkPhase)) * 1.2f;
    } else {
        s_status.weapon_bob_x *= 0.85f;
        s_status.weapon_bob_y *= 0.85f;
    }

    uint32_t alive_p = 0;
    for (int i = 0; i < BO1_MAX_VFX_PARTICLES; i++) {
        if (!s_particles[i].active) continue;
        s_particles[i].life_remaining -= delta_time;
        if (s_particles[i].life_remaining <= 0.0f) {
            s_particles[i].active = 0;
            continue;
        }
        s_particles[i].pos[0] += s_particles[i].vel[0] * delta_time;
        s_particles[i].pos[1] += s_particles[i].vel[1] * delta_time;
        s_particles[i].pos[2] += s_particles[i].vel[2] * delta_time;
        alive_p++;
    }
    s_status.active_particles = alive_p;
}

int AudioVFX_PollAudioEvent(BO1AudioEvent* out_evt) {
    if (!out_evt || s_audioCount == 0) return 0;
    *out_evt = s_audioQueue[s_audioHead];
    s_audioHead = (s_audioHead + 1) % BO1_MAX_AUDIO_QUEUE;
    s_audioCount--;
    return 1;
}

const int16_t* AudioVFX_GetSoundPCM(BO1SoundId id, uint32_t* out_sample_count) {
    if (id <= SFX_NONE || id >= SFX_COUNT) {
        if (out_sample_count) *out_sample_count = 0;
        return nullptr;
    }
    if (out_sample_count) *out_sample_count = s_pcmLengths[id];
    return s_pcmBanks[id];
}

const BO1VFXParticle* AudioVFX_GetParticles(uint32_t* out_max_slots) {
    if (out_max_slots) *out_max_slots = BO1_MAX_VFX_PARTICLES;
    return s_particles;
}

BO1AudioVFXStatus AudioVFX_GetStatus(void) {
    return s_status;
}
