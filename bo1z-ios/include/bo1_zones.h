#pragma once

#include "bo1_entity.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Map & Zone Management System (Fase 7)
// Grafo de zonas, portas compráveis, ativação dinâmica de spawners e FastFile
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_ZONES 16
#define MAX_DOORS 32

typedef struct {
    int32_t zone_id;
    char name[48];
    char fastfile_name[64];
    float bounds_min[3];
    float bounds_max[3];
    int32_t is_active;
    int32_t is_start_zone;
    int32_t spawner_count;
} BO1ZoneDef;

typedef struct {
    int32_t door_id;
    char targetname[48];
    int32_t zone_a;
    int32_t zone_b;
    int32_t cost;
    int32_t is_open;
    float position[3];
    int32_t entity_num;
} BO1DoorLink;

void Zone_Init(void);
void Zone_Shutdown(void);

int  Zone_Register(int32_t zone_id, const char* name, const char* fastfile_name,
                   const float bmin[3], const float bmax[3], int32_t is_start_zone);
int  Zone_RegisterDoor(const char* targetname, int32_t zone_a, int32_t zone_b,
                       int32_t cost, const float pos[3]);

// Carrega layout de mapa independente ("bunker51" ou "zombie_theater")
int  Zone_LoadMapLayout(const char* map_name);

// Desbloqueia porta/zona descontando pontos do jogador e ativando spawners adjacentes
int  Zone_OpenDoor(int32_t door_id, gentity_s* buyer_ent);
int  Zone_OpenDoorByName(const char* targetname, gentity_s* buyer_ent);
int  Zone_Activate(int32_t zone_id, const char* reason);

int  Zone_IsActive(int32_t zone_id);
int  Zone_FindZoneAtPosition(const float pos[3]);
const BO1ZoneDef* Zone_GetById(int32_t zone_id);
const BO1DoorLink* Zone_GetDoor(int32_t door_id);
uint32_t Zone_GetCount(void);
uint32_t Zone_GetDoorCount(void);
uint32_t Zone_GetActiveCount(void);

#ifdef __cplusplus
}
#endif
