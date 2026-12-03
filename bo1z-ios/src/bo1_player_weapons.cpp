#include "bo1_player_weapons.h"
#include "bo1_events.h"
#include "bo1_zones.h"
#include "bo1_gamestate.h"
#include "bo1_spawner.h"
#include "bo1_math.h"
#include "bo1_map_loader.h"
#include "bo1_audio_vfx.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static const BO1WeaponDef s_weaponCatalog[PW_MAX_WEAPONS] = {
    { 0, "M1911-Proto",   45,  8,   80,  0.18f, 1.30f, 1800.0f, 1 },
    { 1, "MP40-Proto",    90,  32,  192, 0.11f, 1.75f, 2200.0f, 1 },
    { 2, "Shotgun-Proto", 180, 6,   48,  0.65f, 2.10f, 950.0f,  4 },
    { 3, "Rifle-Proto",   140, 30,  210, 0.10f, 1.85f, 3200.0f, 1 }
};

static int32_t s_playerEntNum = ENTITYNUM_NONE;
static int s_pwInitialized = 0;

void PW_Init(void) {
    s_playerEntNum = ENTITYNUM_NONE;
    s_pwInitialized = 1;
    printf("[BO1 WEAPONS] Catalogo de %d armas e controlador de jogador inicializado.\n", PW_MAX_WEAPONS);
}

void PW_Shutdown(void) {
    s_playerEntNum = ENTITYNUM_NONE;
    s_pwInitialized = 0;
}

const BO1WeaponDef* PW_GetWeaponDef(int32_t weapon_id) {
    if (weapon_id < 0 || weapon_id >= PW_MAX_WEAPONS) return nullptr;
    return &s_weaponCatalog[weapon_id];
}

gentity_s* PW_SpawnPlayer(const float origin[3]) {
    if (!s_pwInitialized) return nullptr;

    gentity_s* ent = G_BindPlayerClient(0, origin);
    if (!ent || ent->client == nullptr) return nullptr;

    gclient_s* cl = ent->client.get();
    for (int i = 0; i < PW_MAX_WEAPONS; i++) {
        cl->weapon_ids[i] = s_weaponCatalog[i].id;
        cl->clip_ammo[i] = s_weaponCatalog[i].mag_capacity;
        cl->reserve_ammo[i] = s_weaponCatalog[i].default_reserve;
    }
    cl->active_weapon_slot = 0;
    s_playerEntNum = ent->number;
    return ent;
}

gentity_s* PW_GetPlayerEntity(void) {
    if (s_playerEntNum == ENTITYNUM_NONE) return nullptr;
    return G_GetEntity(s_playerEntNum);
}

static void ComputeAimDirection(const gentity_s* player, float out_dir[3]) {
    float yaw_rad = player->angles[1] * (M_PI / 180.0f);
    float pitch_rad = player->angles[0] * (M_PI / 180.0f);
    float cp = cosf(pitch_rad);
    out_dir[0] = cosf(yaw_rad) * cp;
    out_dir[1] = sinf(yaw_rad) * cp;
    out_dir[2] = -sinf(pitch_rad);
    VectorNormalize(out_dir);
}

int PW_FireActiveWeapon(const float aim_dir[3]) {
    gentity_s* player = PW_GetPlayerEntity();
    if (!player || player->client == nullptr || (player->flags & ENT_FLAG_DEAD)) return 0;

    gclient_s* cl = player->client.get();
    if (cl->is_reloading || cl->fire_cooldown > 0.0f) return 0;

    int slot = cl->active_weapon_slot;
    if (slot < 0 || slot >= PW_MAX_WEAPONS) return 0;

    const BO1WeaponDef* wdef = &s_weaponCatalog[cl->weapon_ids[slot]];
    if (cl->clip_ammo[slot] <= 0) {
        PW_StartReload();
        return 0;
    }

    cl->clip_ammo[slot]--;
    cl->fire_cooldown = wdef->fire_interval_sec;

    vec3_t dir;
    if (aim_dir) {
        VectorCopy(aim_dir, dir);
        VectorNormalize(dir);
    } else {
        ComputeAimDirection(player, dir);
    }

    float eye_pos[3] = {
        player->origin[0],
        player->origin[1],
        player->origin[2] + 56.0f
    };

    Evt_Emit(EVT_WEAPON_FIRED, player->number, player->number,
             wdef->id, cl->clip_ammo[slot], wdef->range_units, wdef->name);

    BO1TraceResult tr, wall_tr;
    int hit_ent_ok = G_TraceEntities(eye_pos, dir, wdef->range_units, player->number, &tr);
    int hit_wall_ok = CM_TraceRay(eye_pos, dir, wdef->range_units, &wall_tr);

    if (hit_ent_ok && (!hit_wall_ok || tr.fraction <= wall_tr.fraction)) {
        gentity_s* hit_ent = G_GetEntity(tr.entity_num);
        if (hit_ent && (hit_ent->flags & ENT_FLAG_TAKEDAMAGE)) {
            AudioVFX_NotifyImpact(tr.hit_pos, 1);
            int hit_zone = (tr.hit_pos[2] >= hit_ent->origin[2] + 54.0f) ? 1 : 0;
            int total_dmg = wdef->damage * wdef->pellets;
            int res = G_Damage(hit_ent, player, total_dmg, hit_zone);
            if (res == 2 && hit_ent->eType == ET_ZOMBIE) {
                GS_RecordKill(hit_zone == 1 ? 100 : 60);
            } else if (res == 1 && hit_ent->eType == ET_ZOMBIE) {
                GS_AddScore(10);
            }
            return 2; // Disparo acertou entidade
        }
    } else if (hit_wall_ok) {
        AudioVFX_NotifyImpact(wall_tr.hit_pos, 0);
    }
    return 1; // Disparo realizado
}

int PW_StartReload(void) {
    gentity_s* player = PW_GetPlayerEntity();
    if (!player || player->client == nullptr) return 0;

    gclient_s* cl = player->client.get();
    if (cl->is_reloading) return 0;

    int slot = cl->active_weapon_slot;
    const BO1WeaponDef* wdef = &s_weaponCatalog[cl->weapon_ids[slot]];
    if (cl->clip_ammo[slot] >= wdef->mag_capacity || cl->reserve_ammo[slot] <= 0) {
        return 0;
    }

    float speed_mult = (cl->perks_bitmask & PERK_SPEED_COLA) ? 0.5f : 1.0f;
    cl->is_reloading = 1;
    cl->reload_timer = wdef->reload_duration_sec * speed_mult;
    return 1;
}

int PW_SwitchWeapon(int32_t slot) {
    gentity_s* player = PW_GetPlayerEntity();
    if (!player || player->client == nullptr) return 0;
    if (slot < 0 || slot >= PW_MAX_WEAPONS) return 0;

    gclient_s* cl = player->client.get();
    cl->active_weapon_slot = slot;
    cl->is_reloading = 0;
    cl->reload_timer = 0.0f;
    return 1;
}

int PW_TryInteractNearest(void) {
    gentity_s* player = PW_GetPlayerEntity();
    if (!player || player->client == nullptr || (player->flags & ENT_FLAG_DEAD)) return 0;

    // 1. Verificar porta mais próxima dentro de 140 unidades
    for (uint32_t i = 0; i < Zone_GetDoorCount(); i++) {
        const BO1DoorLink* d = Zone_GetDoor((int32_t)i);
        if (!d || d->is_open) continue;
        float dx = d->position[0] - player->origin[0];
        float dy = d->position[1] - player->origin[1];
        if ((dx * dx + dy * dy) <= (140.0f * 140.0f)) {
            return Zone_OpenDoor(d->door_id, player);
        }
    }

    // 2. Verificar máquina de perk próxima
    gentity_s* perk = G_FindNearestByType(ET_PERK_MACHINE, player->origin, 120.0f);
    if (perk) {
        uint32_t perk_flag = (perk->ai_state != 0) ? (uint32_t)perk->ai_state : PERK_JUGGERNOG;
        if (player->client->score >= perk->cost && !(player->client->perks_bitmask & perk_flag)) {
            player->client->score -= perk->cost;
            player->client->perks_bitmask |= perk_flag;
            if (perk_flag == PERK_JUGGERNOG) {
                player->max_health = 250;
                player->health = 250;
            }
            AudioVFX_TriggerSound(SFX_DOOR_OPEN, perk->origin);
            return 1;
        }
    }

    // 3. Verificar compra/recarga de arma na parede/caixa (ET_WEAPON_PICKUP)
    gentity_s* wallbuy = G_FindNearestByType(ET_WEAPON_PICKUP, player->origin, 120.0f);
    if (wallbuy && player->client->score >= wallbuy->cost) {
        int wslot = (wallbuy->ai_state >= 0 && wallbuy->ai_state < PW_MAX_WEAPONS) ? wallbuy->ai_state : 1;
        player->client->score -= wallbuy->cost;
        const BO1WeaponDef* wdef = &s_weaponCatalog[wslot];
        player->client->clip_ammo[wslot] = wdef->mag_capacity;
        player->client->reserve_ammo[wslot] = wdef->default_reserve;
        PW_SwitchWeapon(wslot);
        AudioVFX_TriggerSound(SFX_WEAPON_RELOAD, wallbuy->origin);
        return 1;
    }

    return 0;
}

void PW_ApplyInput(const usercmd_s* cmd, float delta_time) {
    gentity_s* player = PW_GetPlayerEntity();
    if (!player || player->client == nullptr) return;

    gclient_s* cl = player->client.get();

    // Atualizar temporizadores de arma e recarga
    if (cl->fire_cooldown > 0.0f) {
        cl->fire_cooldown -= delta_time;
        if (cl->fire_cooldown < 0.0f) cl->fire_cooldown = 0.0f;
    }

    if (cl->is_reloading) {
        cl->reload_timer -= delta_time;
        if (cl->reload_timer <= 0.0f) {
            int slot = cl->active_weapon_slot;
            const BO1WeaponDef* wdef = &s_weaponCatalog[cl->weapon_ids[slot]];
            int needed = wdef->mag_capacity - cl->clip_ammo[slot];
            int take = (cl->reserve_ammo[slot] < needed) ? cl->reserve_ammo[slot] : needed;
            cl->clip_ammo[slot] += take;
            cl->reserve_ammo[slot] -= take;
            cl->is_reloading = 0;
            cl->reload_timer = 0.0f;
            Evt_Emit(EVT_WEAPON_RELOADED, player->number, player->number,
                     wdef->id, cl->clip_ammo[slot], 0.0f, wdef->name);
        }
    }

    if (!cmd) {
        VectorClear(player->velocity);
        return;
    }

    // Ângulos do jogador (conversão de short-angles para graus)
    player->angles[0] = (float)cmd->angles[0] * (360.0f / 65536.0f);
    if (player->angles[0] > 80.0f) player->angles[0] = 80.0f;
    if (player->angles[0] < -80.0f) player->angles[0] = -80.0f;
    player->angles[1] = (float)cmd->angles[1] * (360.0f / 65536.0f);
    player->angles[2] = 0.0f;

    // Movimentação planar em relação ao yaw
    float fwd = (float)cmd->forwardmove / 127.0f;
    float right = (float)cmd->rightmove / 127.0f;
    float yaw_rad = player->angles[1] * (M_PI / 180.0f);
    float fx = cosf(yaw_rad), fy = sinf(yaw_rad);
    float rx = sinf(yaw_rad), ry = -cosf(yaw_rad);

    float speed = 190.0f;
    player->velocity[0] = (fx * fwd + rx * right) * speed;
    player->velocity[1] = (fy * fwd + ry * right) * speed;
    player->velocity[2] = 0.0f;

    // Ações de botões
    if ((cmd->buttons & BTN_SWITCH_WPN) && !(cl->buttons_prev & BTN_SWITCH_WPN)) {
        PW_SwitchWeapon((cl->active_weapon_slot + 1) % PW_MAX_WEAPONS);
    }
    if (cmd->buttons & BTN_RELOAD) {
        PW_StartReload();
    }
    if ((cmd->buttons & BTN_ACTIVATE) && !(cl->buttons_prev & BTN_ACTIVATE)) {
        PW_TryInteractNearest();
    }
    if (cmd->buttons & BTN_ATTACK) {
        PW_FireActiveWeapon(nullptr);
    }

    cl->buttons_prev = cmd->buttons;
}

BO1PlayerHUDState PW_GetHUDState(void) {
    BO1PlayerHUDState hud;
    memset(&hud, 0, sizeof(hud));
    hud.player_ent_num = ENTITYNUM_NONE;

    BO1GameSessionState gs = GS_GetSession();
    BO1SpawnerStats sp = Spawner_GetStats();
    BO1AudioVFXStatus avx = AudioVFX_GetStatus();

    hud.current_round = gs.current_round;
    hud.zombies_alive = sp.zombies_alive;
    hud.zombies_remaining = sp.zombies_alive + sp.zombies_remaining_in_round;
    hud.game_over = (gs.current_state == GS_GAME_OVER) ? 1 : 0;
    hud.paused = (gs.current_state == GS_PAUSED) ? 1 : 0;
    hud.hitmarker_active = (avx.hitmarker_timer > 0.0f) ? 1 : 0;
    hud.damage_flash = avx.damage_flash_timer;

    gentity_s* player = PW_GetPlayerEntity();
    if (!player || player->client == nullptr) return hud;

    gclient_s* cl = player->client.get();
    int slot = cl->active_weapon_slot;
    const BO1WeaponDef* wdef = &s_weaponCatalog[cl->weapon_ids[slot]];

    hud.player_ent_num = player->number;
    hud.health = player->health;
    hud.max_health = player->max_health;
    hud.score = cl->score;
    hud.kills = cl->kills;
    hud.active_slot = slot;
    strncpy(hud.active_weapon_name, wdef->name, sizeof(hud.active_weapon_name) - 1);
    hud.clip_ammo = cl->clip_ammo[slot];
    hud.reserve_ammo = cl->reserve_ammo[slot];
    hud.is_reloading = cl->is_reloading;
    VectorCopy(player->origin, hud.origin);
    hud.yaw_deg = player->angles[1];

    // Prompt contextual para interação próxima
    for (uint32_t i = 0; i < Zone_GetDoorCount(); i++) {
        const BO1DoorLink* d = Zone_GetDoor((int32_t)i);
        if (!d || d->is_open) continue;
        float dx = d->position[0] - player->origin[0];
        float dy = d->position[1] - player->origin[1];
        if ((dx * dx + dy * dy) <= (140.0f * 140.0f)) {
            hud.interact_cost = d->cost;
            snprintf(hud.interact_prompt, sizeof(hud.interact_prompt), "Abrir %s (%d)", d->targetname, d->cost);
            return hud;
        }
    }

    gentity_s* perk = G_FindNearestByType(ET_PERK_MACHINE, player->origin, 120.0f);
    if (perk) {
        uint32_t pflag = (perk->ai_state != 0) ? (uint32_t)perk->ai_state : PERK_JUGGERNOG;
        if (!(cl->perks_bitmask & pflag)) {
            hud.interact_cost = perk->cost;
            snprintf(hud.interact_prompt, sizeof(hud.interact_prompt), "%s (%d)",
                     pflag == PERK_SPEED_COLA ? "SpeedCola" : "Juggernog", perk->cost);
            return hud;
        }
    }

    gentity_s* wallbuy = G_FindNearestByType(ET_WEAPON_PICKUP, player->origin, 120.0f);
    if (wallbuy) {
        int wslot = (wallbuy->ai_state >= 0 && wallbuy->ai_state < PW_MAX_WEAPONS) ? wallbuy->ai_state : 1;
        hud.interact_cost = wallbuy->cost;
        snprintf(hud.interact_prompt, sizeof(hud.interact_prompt), "%s (%d)", s_weaponCatalog[wslot].name, wallbuy->cost);
    }

    return hud;
}
