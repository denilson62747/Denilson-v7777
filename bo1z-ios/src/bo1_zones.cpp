#include "bo1_zones.h"
#include "bo1_spawner.h"
#include "bo1_events.h"
#include "bo1_math.h"
#include "bo1_asset_loaders.h"
#include "bo1_map_loader.h"
#include <stdio.h>
#include <string.h>

static BO1ZoneDef s_zones[MAX_ZONES];
static uint32_t s_zoneCount = 0;
static BO1DoorLink s_doors[MAX_DOORS];
static uint32_t s_doorCount = 0;
static int s_zoneInitialized = 0;

void Zone_Init(void) {
    memset(s_zones, 0, sizeof(s_zones));
    memset(s_doors, 0, sizeof(s_doors));
    s_zoneCount = 0;
    s_doorCount = 0;
    s_zoneInitialized = 1;
    printf("[BO1 ZONES] Gerenciador de Zonas e Portas inicializado.\n");
}

void Zone_Shutdown(void) {
    s_zoneCount = 0;
    s_doorCount = 0;
    s_zoneInitialized = 0;
    printf("[BO1 ZONES] Gerenciador de Zonas encerrado.\n");
}

int Zone_Register(int32_t zone_id, const char* name, const char* fastfile_name,
                  const float bmin[3], const float bmax[3], int32_t is_start_zone) {
    if (!s_zoneInitialized || s_zoneCount >= MAX_ZONES || !name) return 0;

    BO1ZoneDef* z = &s_zones[s_zoneCount++];
    memset(z, 0, sizeof(BO1ZoneDef));
    z->zone_id = zone_id;
    strncpy(z->name, name, sizeof(z->name) - 1);
    if (fastfile_name) {
        strncpy(z->fastfile_name, fastfile_name, sizeof(z->fastfile_name) - 1);
    }
    if (bmin) VectorCopy(bmin, z->bounds_min);
    if (bmax) VectorCopy(bmax, z->bounds_max);
    z->is_start_zone = is_start_zone;
    z->is_active = is_start_zone ? 1 : 0;

    if (z->is_active) {
        Evt_Emit(EVT_ZONE_UNLOCKED, -1, -1, z->zone_id, 1, 0.0f, z->name);
    }
    return 1;
}

int Zone_RegisterDoor(const char* targetname, int32_t zone_a, int32_t zone_b,
                      int32_t cost, const float pos[3]) {
    if (!s_zoneInitialized || s_doorCount >= MAX_DOORS || !targetname) return -1;

    int32_t id = (int32_t)s_doorCount;
    BO1DoorLink* d = &s_doors[s_doorCount++];
    memset(d, 0, sizeof(BO1DoorLink));
    d->door_id = id;
    strncpy(d->targetname, targetname, sizeof(d->targetname) - 1);
    d->zone_a = zone_a;
    d->zone_b = zone_b;
    d->cost = cost;
    d->is_open = 0;
    if (pos) VectorCopy(pos, d->position);

    // Criar entidade de trigger correspondente na Arena Hunk
    gentity_s* ent = G_Spawn(ET_DOOR_TRIGGER, "trigger_use_door", targetname);
    if (ent) {
        ent->flags = ENT_FLAG_SOLID | ENT_FLAG_INTERACTABLE;
        ent->cost = cost;
        ent->zone_id = zone_a;
        if (pos) VectorCopy(pos, ent->origin);
        float mins[3] = { -40.0f, -40.0f, 0.0f };
        float maxs[3] = {  40.0f,  40.0f, 96.0f };
        G_SetBounds(ent, mins, maxs);
        d->entity_num = ent->number;
    } else {
        d->entity_num = ENTITYNUM_NONE;
    }

    return id;
}

int Zone_Activate(int32_t zone_id, const char* reason) {
    if (!s_zoneInitialized) return 0;
    for (uint32_t i = 0; i < s_zoneCount; i++) {
        if (s_zones[i].zone_id == zone_id) {
            if (!s_zones[i].is_active) {
                s_zones[i].is_active = 1;
                printf("[BO1 ZONES] Zona %d (\"%s\") ATIVADA (%s).\n",
                       zone_id, s_zones[i].name, reason ? reason : "unlock");
                Evt_Emit(EVT_ZONE_UNLOCKED, -1, -1, zone_id, 0, 0.0f, s_zones[i].name);
            }
            return 1;
        }
    }
    return 0;
}

int Zone_OpenDoor(int32_t door_id, gentity_s* buyer_ent) {
    if (!s_zoneInitialized || door_id < 0 || (uint32_t)door_id >= s_doorCount) return 0;
    BO1DoorLink* d = &s_doors[door_id];
    if (d->is_open) return 0;

    if (buyer_ent && buyer_ent->client != nullptr) {
        if (buyer_ent->client->score < d->cost) {
            printf("[BO1 ZONES] Pontos insuficientes para \"%s\": precisa %d, possui %d.\n",
                   d->targetname, d->cost, buyer_ent->client->score);
            return 0;
        }
        buyer_ent->client->score -= d->cost;
    }

    d->is_open = 1;
    if (d->entity_num != ENTITYNUM_NONE) {
        gentity_s* door_ent = G_GetEntity(d->entity_num);
        if (door_ent) {
            door_ent->flags |= ENT_FLAG_DOOR_OPEN;
            door_ent->flags &= ~ENT_FLAG_SOLID;
        }
    }

    Zone_Activate(d->zone_a, d->targetname);
    Zone_Activate(d->zone_b, d->targetname);

    int buyer_num = buyer_ent ? buyer_ent->number : ENTITYNUM_NONE;
    Evt_Emit(EVT_DOOR_OPENED, d->entity_num, buyer_num, d->door_id, d->cost, 0.0f, d->targetname);
    printf("[BO1 ZONES] Porta \"%s\" aberta! Zonas %d e %d conectadas.\n",
           d->targetname, d->zone_a, d->zone_b);
    return 1;
}

int Zone_OpenDoorByName(const char* targetname, gentity_s* buyer_ent) {
    if (!s_zoneInitialized || !targetname) return 0;
    for (uint32_t i = 0; i < s_doorCount; i++) {
        if (strcmp(s_doors[i].targetname, targetname) == 0) {
            return Zone_OpenDoor((int32_t)i, buyer_ent);
        }
    }
    return 0;
}

int Zone_IsActive(int32_t zone_id) {
    for (uint32_t i = 0; i < s_zoneCount; i++) {
        if (s_zones[i].zone_id == zone_id) {
            return s_zones[i].is_active;
        }
    }
    return 0;
}

int Zone_FindZoneAtPosition(const float pos[3]) {
    if (!pos) return -1;
    for (uint32_t i = 0; i < s_zoneCount; i++) {
        const BO1ZoneDef* z = &s_zones[i];
        if (pos[0] >= z->bounds_min[0] && pos[0] <= z->bounds_max[0] &&
            pos[1] >= z->bounds_min[1] && pos[1] <= z->bounds_max[1] &&
            pos[2] >= z->bounds_min[2] && pos[2] <= z->bounds_max[2]) {
            return z->zone_id;
        }
    }
    return -1;
}

const BO1ZoneDef* Zone_GetById(int32_t zone_id) {
    for (uint32_t i = 0; i < s_zoneCount; i++) {
        if (s_zones[i].zone_id == zone_id) return &s_zones[i];
    }
    return nullptr;
}

const BO1DoorLink* Zone_GetDoor(int32_t door_id) {
    if (door_id < 0 || (uint32_t)door_id >= s_doorCount) return nullptr;
    return &s_doors[door_id];
}

uint32_t Zone_GetCount(void) { return s_zoneCount; }
uint32_t Zone_GetDoorCount(void) { return s_doorCount; }

uint32_t Zone_GetActiveCount(void) {
    uint32_t c = 0;
    for (uint32_t i = 0; i < s_zoneCount; i++) {
        if (s_zones[i].is_active) c++;
    }
    return c;
}

int Zone_LoadMapLayout(const char* map_name) {
    if (!s_zoneInitialized || !map_name) return 0;

    // Reiniciar tabelas de zonas e portas para o mapa solicitado
    memset(s_zones, 0, sizeof(s_zones));
    memset(s_doors, 0, sizeof(s_doors));
    s_zoneCount = 0;
    s_doorCount = 0;

    // Se o FastFile ativo possuir ASSET_TYPE_MAP_ENTS, carregar layout e entidades diretamente do mapa
    if (MapLoader_PopulateEntities(map_name)) {
        for (uint32_t i = 0; i < s_zoneCount; i++) {
            s_zones[i].spawner_count = (int32_t)Spawner_GetPointCountInZone(s_zones[i].zone_id);
        }
        printf("[BO1 ZONES] Layout \"%s\" carregado via MAP_ENTS: %u zonas, %u portas, %u spawners.\n",
               map_name, s_zoneCount, s_doorCount, Spawner_GetPointCount());
        return 1;
    }

    // Fallback independente quando apenas FastFile mínimo (Fase 7) estiver carregado
    float z0_min[3] = { -600.0f, -600.0f, -64.0f };
    float z0_max[3] = {  600.0f,  600.0f, 300.0f };
    Zone_Register(0, "start_foyer", map_name, z0_min, z0_max, 1);

    float z1_min[3] = {  600.0f, -600.0f, -64.0f };
    float z1_max[3] = { 1600.0f,  600.0f, 300.0f };
    Zone_Register(1, "east_wing", map_name, z1_min, z1_max, 0);

    float z2_min[3] = { -600.0f,  600.0f, -64.0f };
    float z2_max[3] = { 1600.0f, 1600.0f, 300.0f };
    Zone_Register(2, "reactor_hall", map_name, z2_min, z2_max, 0);

    float d0_pos[3] = { 600.0f, 0.0f, 0.0f };
    float d1_pos[3] = { 900.0f, 600.0f, 0.0f };
    Zone_RegisterDoor("door_east_wing", 0, 1, 750, d0_pos);
    Zone_RegisterDoor("door_reactor_hall", 1, 2, 1250, d1_pos);

    float sp0[3] = { -420.0f,  350.0f, 0.0f };
    float sp1[3] = {  420.0f, -350.0f, 0.0f };
    float sp2[3] = { 1100.0f,  250.0f, 0.0f };
    float sp3[3] = { 1200.0f, 1200.0f, 0.0f };

    Spawner_RegisterPoint(0, sp0, 1);
    Spawner_RegisterPoint(0, sp1, 1);
    Spawner_RegisterPoint(1, sp2, 1);
    Spawner_RegisterPoint(2, sp3, 0);

    s_zones[0].spawner_count = 2;
    s_zones[1].spawner_count = 1;
    s_zones[2].spawner_count = 1;

    gentity_s* perk = G_Spawn(ET_PERK_MACHINE, "perk_vending", "jugg_machine");
    if (perk) {
        perk->flags = ENT_FLAG_SOLID | ENT_FLAG_INTERACTABLE;
        perk->cost = 2500;
        perk->zone_id = 1;
        perk->ai_state = (int32_t)PERK_JUGGERNOG;
        perk->origin[0] = 850.0f; perk->origin[1] = -200.0f; perk->origin[2] = 0.0f;
        BO1ModelAsset* pmod = Model_Find("xmodel/perk_machine_synth", nullptr);
        if (pmod) perk->model_asset = (void*)pmod;
    }

    gentity_s* wallbuy = G_Spawn(ET_WEAPON_PICKUP, "weapon_wallbuy", "wallbuy_smg");
    if (wallbuy) {
        wallbuy->flags = ENT_FLAG_SOLID | ENT_FLAG_INTERACTABLE;
        wallbuy->cost = 1200;
        wallbuy->zone_id = 0;
        wallbuy->ai_state = 1;
        wallbuy->origin[0] = 200.0f; wallbuy->origin[1] = 250.0f; wallbuy->origin[2] = 0.0f;
        BO1ModelAsset* cmod = Model_Find("xmodel/supply_crate_synth", nullptr);
        if (cmod) wallbuy->model_asset = (void*)cmod;
    }

    printf("[BO1 ZONES] Layout \"%s\" configurado: %u zonas, %u portas, %u spawners.\n",
           map_name, s_zoneCount, s_doorCount, Spawner_GetPointCount());
    return 1;
}
