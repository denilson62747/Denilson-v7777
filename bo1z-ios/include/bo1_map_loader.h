#pragma once

#include "bo1_types.h"
#include "bo1_ptr32.h"
#include "bo1_entity.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Map Geometry, ClipMap, MapEnts & Collision (Fases 8-9)
// Carregamento independente de mapas, brushes com cplane_s, zonas/spawners
// ============================================================================

#define MAP_MAGIC_GWSP      0x50535747 // "GWSP"
#define MAP_MAGIC_CLIP      0x50494C43 // "CLIP"
#define MAP_MAGIC_ENTS      0x53544E45 // "ENTS"
#define MAX_MAP_BRUSHES     64

#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 4)

struct BO1MapBrushBinary {
    float mins[3];
    float maxs[3];
    uint32_t contents;        // 1 = solid wall, 2 = floor, 4 = prop
    uint32_t color_rgba;
    char material_name[64];
};

struct BO1MapWorldHeader {
    uint32_t magic;           // "GWSP"
    uint32_t brush_count;
    float spawn_origin[3];
    char zone_name[48];
};

struct BO1ClipMapHeader {
    uint32_t magic;           // "CLIP"
    uint32_t brush_count;
    uint32_t plane_count;
};

struct BO1MapEntsHeader {
    uint32_t magic;           // "ENTS"
    uint32_t zone_count;
    uint32_t door_count;
    uint32_t spawner_count;
    uint32_t prop_count;
};

struct BO1MapZoneBinary {
    int32_t zone_id;
    char name[48];
    float bounds_min[3];
    float bounds_max[3];
    int32_t is_start_zone;
};

struct BO1MapDoorBinary {
    char targetname[48];
    int32_t zone_a;
    int32_t zone_b;
    int32_t cost;
    float position[3];
    char model_name[64];
};

struct BO1MapSpawnerBinary {
    int32_t zone_id;
    float origin[3];
    int32_t has_barricade;
};

struct BO1MapPropBinary {
    uint32_t eType;
    char classname[32];
    char targetname[32];
    int32_t zone_id;
    int32_t cost;
    int32_t item_id;          // weapon_id ou PERK_* bitmask
    float origin[3];
    char model_name[64];
};

struct BO1LoadedBrush {
    float mins[3];
    float maxs[3];
    cplane_s planes[6];       // 6 planos cardinais compatíveis com cplane_s (20B)
    uint32_t contents;
    uint32_t color_rgba;
    int32_t material_index;
    ArenaPtr<const char> material_name;
};

#pragma pack(pop)

static_assert(sizeof(BO1MapBrushBinary) == 96, "BO1MapBrushBinary = 96 bytes");
static_assert(sizeof(BO1MapWorldHeader) == 68, "BO1MapWorldHeader = 68 bytes");
static_assert(sizeof(BO1ClipMapHeader) == 12, "BO1ClipMapHeader = 12 bytes");
static_assert(sizeof(BO1MapEntsHeader) == 20, "BO1MapEntsHeader = 20 bytes");
static_assert(sizeof(BO1MapZoneBinary) == 80, "BO1MapZoneBinary = 80 bytes");
static_assert(sizeof(BO1MapDoorBinary) == 136, "BO1MapDoorBinary = 136 bytes");
static_assert(sizeof(BO1MapSpawnerBinary) == 20, "BO1MapSpawnerBinary = 20 bytes");
static_assert(sizeof(BO1MapPropBinary) == 156, "BO1MapPropBinary = 156 bytes");
static_assert(sizeof(BO1LoadedBrush) == 160, "BO1LoadedBrush = 160 bytes");

typedef struct {
    int loaded;
    int has_map_ents;
    char map_name[48];
    uint32_t brush_count;
    uint32_t plane_count;
    uint32_t ents_zone_count;
    uint32_t ents_door_count;
    uint32_t ents_spawner_count;
    uint32_t ents_prop_count;
    float spawn_origin[3];
} BO1MapStatus;

void MapLoader_Init(void);
void MapLoader_Reset(void);
void MapLoader_Shutdown(void);

// Carrega GAMEWORLD_SP + CLIPMAP_SP + MAP_ENTS do FastFile ativo para a Arena Hunk
int  MapLoader_LoadFromDB(const char* map_name);
int  MapLoader_PopulateEntities(const char* map_name);
BO1MapStatus MapLoader_GetStatus(void);
const BO1LoadedBrush* MapLoader_GetBrushes(uint32_t* out_count);

// Colisões contra CLIPMAP_SP (cplane_s / AABB)
int  CM_TraceRay(const float start[3], const float dir[3], float max_dist, BO1TraceResult* out_trace);
int  CM_ResolvePlayerMovement(float pos[3], const float radius, const float height, float vel[3], float delta_time);

// Gerador completo de FastFile sintético de mapa (Texturas + Materiais + XModels + ClipMap + GameWorld + MapEnts)
int  DB_CreateSyntheticMapFastFile(const char* output_path, const char* zone_name, int enable_zlib);

#ifdef __cplusplus
}
#endif
