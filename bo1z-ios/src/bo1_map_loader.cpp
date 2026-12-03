#include "bo1_map_loader.h"
#include "bo1_asset_loaders.h"
#include "bo1_fastfile.h"
#include "bo1_memory.h"
#include "bo1_math.h"
#include "bo1_zones.h"
#include "bo1_spawner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static BO1LoadedBrush s_brushes[MAX_MAP_BRUSHES];
static uint32_t s_brushCount = 0;
static BO1MapStatus s_mapStatus;
static int s_mapInitialized = 0;

static void PopulateBrushPlanes(BO1LoadedBrush* b) {
    // 6 planos alinhados aos eixos (+X, -X, +Y, -Y, +Z, -Z) no formato cplane_s
    memset(b->planes, 0, sizeof(b->planes));

    b->planes[0].normal[0] =  1.0f; b->planes[0].dist =  b->maxs[0]; b->planes[0].type = 0;
    b->planes[1].normal[0] = -1.0f; b->planes[1].dist = -b->mins[0]; b->planes[1].type = 0; b->planes[1].signbits = 1;
    b->planes[2].normal[1] =  1.0f; b->planes[2].dist =  b->maxs[1]; b->planes[2].type = 1;
    b->planes[3].normal[1] = -1.0f; b->planes[3].dist = -b->mins[1]; b->planes[3].type = 1; b->planes[3].signbits = 2;
    b->planes[4].normal[2] =  1.0f; b->planes[4].dist =  b->maxs[2]; b->planes[4].type = 2;
    b->planes[5].normal[2] = -1.0f; b->planes[5].dist = -b->mins[2]; b->planes[5].type = 2; b->planes[5].signbits = 4;
}

static const char* AllocMapString(const char* s) {
    if (!s || !s[0]) return nullptr;
    size_t len = strlen(s) + 1;
    char* dst = (char*)Hunk_AllocLow((int)len, "MapMatName");
    if (!dst) return nullptr;
    memcpy(dst, s, len);
    return dst;
}

void MapLoader_Init(void) {
    memset((void*)s_brushes, 0, sizeof(s_brushes));
    memset(&s_mapStatus, 0, sizeof(s_mapStatus));
    s_brushCount = 0;
    s_mapInitialized = 1;
    printf("[BO1 MAP] Subsistema de carregamento de mapas e colisoes (cplane_s) inicializado.\n");
}

void MapLoader_Reset(void) {
    memset((void*)s_brushes, 0, sizeof(s_brushes));
    memset(&s_mapStatus, 0, sizeof(s_mapStatus));
    s_brushCount = 0;
}

void MapLoader_Shutdown(void) {
    MapLoader_Reset();
    s_mapInitialized = 0;
}

int MapLoader_LoadFromDB(const char* map_name) {
    if (!s_mapInitialized || !map_name || !map_name[0]) return 0;

    char gw_name[64];
    char clip_name[64];
    char ents_name[64];
    snprintf(gw_name, sizeof(gw_name), "maps/%s.d3dbsp", map_name);
    snprintf(clip_name, sizeof(clip_name), "clip/%s.clip", map_name);
    snprintf(ents_name, sizeof(ents_name), "maps/%s.ents", map_name);

    XAssetEntry gw_entry, clip_entry, ents_entry;
    if (!DB_FindXAsset(ASSET_TYPE_GAMEWORLD_SP, gw_name, &gw_entry) || gw_entry.header == nullptr) {
        return 0;
    }
    if (gw_entry.data_size < sizeof(BO1MapWorldHeader)) return 0;

    const uint8_t* gw_raw = (const uint8_t*)gw_entry.header.get();
    BO1MapWorldHeader gw_hdr;
    memcpy(&gw_hdr, gw_raw, sizeof(gw_hdr));
    if (gw_hdr.magic != MAP_MAGIC_GWSP || gw_hdr.brush_count > MAX_MAP_BRUSHES) return 0;
    if (gw_entry.data_size < sizeof(gw_hdr) + gw_hdr.brush_count * sizeof(BO1MapBrushBinary)) return 0;

    s_brushCount = 0;
    memset((void*)s_brushes, 0, sizeof(s_brushes));

    for (uint32_t i = 0; i < gw_hdr.brush_count; i++) {
        BO1MapBrushBinary bbin;
        memcpy(&bbin, gw_raw + sizeof(gw_hdr) + i * sizeof(BO1MapBrushBinary), sizeof(bbin));
        bbin.material_name[63] = '\0';

        BO1LoadedBrush* dst = &s_brushes[s_brushCount++];
        VectorCopy(bbin.mins, dst->mins);
        VectorCopy(bbin.maxs, dst->maxs);
        PopulateBrushPlanes(dst);
        dst->contents = bbin.contents;
        dst->color_rgba = bbin.color_rgba;
        dst->material_name = AllocMapString(bbin.material_name);
        dst->material_index = -1;

        if (bbin.material_name[0]) {
            DB_AddAssetRef(ASSET_TYPE_GAMEWORLD_SP, gw_name, ASSET_TYPE_MATERIAL, bbin.material_name);
            dst->material_index = Mat_LoadFromAsset(bbin.material_name);
        }
    }

    uint32_t clip_planes = s_brushCount * 6u;
    if (DB_FindXAsset(ASSET_TYPE_CLIPMAP_SP, clip_name, &clip_entry) &&
        clip_entry.header != nullptr && clip_entry.data_size >= sizeof(BO1ClipMapHeader)) {
        BO1ClipMapHeader chdr;
        memcpy(&chdr, clip_entry.header.get(), sizeof(chdr));
        if (chdr.magic == MAP_MAGIC_CLIP) {
            clip_planes = chdr.plane_count;
            DB_AddAssetRef(ASSET_TYPE_GAMEWORLD_SP, gw_name, ASSET_TYPE_CLIPMAP_SP, clip_name);
        }
    }

    memset(&s_mapStatus, 0, sizeof(s_mapStatus));
    s_mapStatus.loaded = 1;
    strncpy(s_mapStatus.map_name, map_name, 47);
    s_mapStatus.brush_count = s_brushCount;
    s_mapStatus.plane_count = clip_planes;
    VectorCopy(gw_hdr.spawn_origin, s_mapStatus.spawn_origin);

    if (DB_FindXAsset(ASSET_TYPE_MAP_ENTS, ents_name, &ents_entry) &&
        ents_entry.header != nullptr && ents_entry.data_size >= sizeof(BO1MapEntsHeader)) {
        BO1MapEntsHeader ehdr;
        memcpy(&ehdr, ents_entry.header.get(), sizeof(ehdr));
        size_t need = sizeof(BO1MapEntsHeader) +
                      (size_t)ehdr.zone_count * sizeof(BO1MapZoneBinary) +
                      (size_t)ehdr.door_count * sizeof(BO1MapDoorBinary) +
                      (size_t)ehdr.spawner_count * sizeof(BO1MapSpawnerBinary) +
                      (size_t)ehdr.prop_count * sizeof(BO1MapPropBinary);
        if (ehdr.magic == MAP_MAGIC_ENTS && ents_entry.data_size >= need) {
            s_mapStatus.has_map_ents = 1;
            s_mapStatus.ents_zone_count = ehdr.zone_count;
            s_mapStatus.ents_door_count = ehdr.door_count;
            s_mapStatus.ents_spawner_count = ehdr.spawner_count;
            s_mapStatus.ents_prop_count = ehdr.prop_count;
            DB_AddAssetRef(ASSET_TYPE_GAMEWORLD_SP, gw_name, ASSET_TYPE_MAP_ENTS, ents_name);
        }
    }

    printf("[BO1 MAP] Mapa \"%s\" carregado: %u brushes, %u cplane_s (MAP_ENTS=%s).\n",
           s_mapStatus.map_name, s_mapStatus.brush_count, s_mapStatus.plane_count,
           s_mapStatus.has_map_ents ? "SIM" : "NAO");
    return 1;
}

int MapLoader_PopulateEntities(const char* map_name) {
    if (!s_mapInitialized || !map_name || !map_name[0]) return 0;

    char ents_name[64];
    snprintf(ents_name, sizeof(ents_name), "maps/%s.ents", map_name);
    XAssetEntry ents_entry;
    if (!DB_FindXAsset(ASSET_TYPE_MAP_ENTS, ents_name, &ents_entry) ||
        ents_entry.header == nullptr || ents_entry.data_size < sizeof(BO1MapEntsHeader)) {
        return 0;
    }

    const uint8_t* raw = (const uint8_t*)ents_entry.header.get();
    BO1MapEntsHeader ehdr;
    memcpy(&ehdr, raw, sizeof(ehdr));
    if (ehdr.magic != MAP_MAGIC_ENTS) return 0;

    size_t need = sizeof(BO1MapEntsHeader) +
                  (size_t)ehdr.zone_count * sizeof(BO1MapZoneBinary) +
                  (size_t)ehdr.door_count * sizeof(BO1MapDoorBinary) +
                  (size_t)ehdr.spawner_count * sizeof(BO1MapSpawnerBinary) +
                  (size_t)ehdr.prop_count * sizeof(BO1MapPropBinary);
    if (ents_entry.data_size < need) return 0;

    size_t off = sizeof(BO1MapEntsHeader);

    // 1. Zonas definidas pelo mapa
    for (uint32_t i = 0; i < ehdr.zone_count; i++) {
        BO1MapZoneBinary zb;
        memcpy(&zb, raw + off, sizeof(zb));
        off += sizeof(zb);
        zb.name[47] = '\0';
        Zone_Register(zb.zone_id, zb.name, map_name, zb.bounds_min, zb.bounds_max, zb.is_start_zone);
    }

    // 2. Portas compráveis definidas pelo mapa (com vínculo de XModel)
    for (uint32_t i = 0; i < ehdr.door_count; i++) {
        BO1MapDoorBinary db;
        memcpy(&db, raw + off, sizeof(db));
        off += sizeof(db);
        db.targetname[47] = '\0';
        db.model_name[63] = '\0';

        int32_t did = Zone_RegisterDoor(db.targetname, db.zone_a, db.zone_b, db.cost, db.position);
        const BO1DoorLink* dl = Zone_GetDoor(did);
        if (dl && dl->entity_num != ENTITYNUM_NONE && db.model_name[0]) {
            DB_AddAssetRef(ASSET_TYPE_MAP_ENTS, ents_name, ASSET_TYPE_XMODEL, db.model_name);
            int32_t midx = Model_LoadFromAsset(db.model_name);
            gentity_s* dent = G_GetEntity(dl->entity_num);
            if (dent && midx >= 0) {
                dent->model_asset = (void*)Model_Find(db.model_name, nullptr);
            }
        }
    }

    // 3. Pontos de spawn de inimigos definidos pelo mapa
    for (uint32_t i = 0; i < ehdr.spawner_count; i++) {
        BO1MapSpawnerBinary sb;
        memcpy(&sb, raw + off, sizeof(sb));
        off += sizeof(sb);
        Spawner_RegisterPoint(sb.zone_id, sb.origin, sb.has_barricade);
    }

    // 4. Máquinas de Perk / Wallbuys / Props com modelos 3D do FastFile
    for (uint32_t i = 0; i < ehdr.prop_count; i++) {
        BO1MapPropBinary pb;
        memcpy(&pb, raw + off, sizeof(pb));
        off += sizeof(pb);
        pb.classname[31] = '\0';
        pb.targetname[31] = '\0';
        pb.model_name[63] = '\0';

        gentity_s* prop = G_Spawn((BO1EntityType)pb.eType, pb.classname, pb.targetname);
        if (prop) {
            prop->flags = ENT_FLAG_SOLID | ENT_FLAG_INTERACTABLE;
            prop->zone_id = pb.zone_id;
            prop->cost = pb.cost;
            prop->ai_state = pb.item_id;
            VectorCopy(pb.origin, prop->origin);
            float pmin[3] = { -24.0f, -24.0f, 0.0f };
            float pmax[3] = {  24.0f,  24.0f, 80.0f };
            G_SetBounds(prop, pmin, pmax);
            if (pb.model_name[0]) {
                DB_AddAssetRef(ASSET_TYPE_MAP_ENTS, ents_name, ASSET_TYPE_XMODEL, pb.model_name);
                if (Model_LoadFromAsset(pb.model_name) >= 0) {
                    prop->model_asset = (void*)Model_Find(pb.model_name, nullptr);
                }
            }
        }
    }

    printf("[BO1 MAP] Entidades do mapa \"%s\" populadas: %u zonas, %u portas, %u spawners, %u props.\n",
           map_name, ehdr.zone_count, ehdr.door_count, ehdr.spawner_count, ehdr.prop_count);
    return 1;
}

BO1MapStatus MapLoader_GetStatus(void) {
    return s_mapStatus;
}

const BO1LoadedBrush* MapLoader_GetBrushes(uint32_t* out_count) {
    if (out_count) *out_count = s_brushCount;
    return s_brushes;
}

static int RayIntersectsBrushAABB(const float ro[3], const float rd[3],
                                  const float bmin[3], const float bmax[3],
                                  float max_dist, float* out_t, float out_normal[3]) {
    float tmin = 0.0f;
    float tmax = max_dist;
    int hit_axis = -1;
    float hit_sign = 0.0f;

    for (int a = 0; a < 3; a++) {
        if (fabsf(rd[a]) < 1e-6f) {
            if (ro[a] < bmin[a] || ro[a] > bmax[a]) return 0;
        } else {
            float inv = 1.0f / rd[a];
            float t1 = (bmin[a] - ro[a]) * inv;
            float t2 = (bmax[a] - ro[a]) * inv;
            float sign = -1.0f;
            if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; sign = 1.0f; }
            if (t1 > tmin) { tmin = t1; hit_axis = a; hit_sign = sign; }
            if (t2 < tmax) { tmax = t2; }
            if (tmin > tmax) return 0;
        }
    }
    if (tmin < 0.0f || tmin > max_dist) return 0;
    *out_t = tmin;
    if (out_normal) {
        out_normal[0] = out_normal[1] = out_normal[2] = 0.0f;
        if (hit_axis >= 0) out_normal[hit_axis] = hit_sign;
        else out_normal[2] = 1.0f;
    }
    return 1;
}

int CM_TraceRay(const float start[3], const float dir[3], float max_dist, BO1TraceResult* out_trace) {
    if (!out_trace) return 0;
    memset(out_trace, 0, sizeof(BO1TraceResult));
    out_trace->entity_num = ENTITYNUM_NONE;
    out_trace->fraction = 1.0f;

    if (!s_mapInitialized || s_brushCount == 0 || !start || !dir || max_dist <= 0.0f) return 0;

    vec3_t ndir;
    VectorCopy(dir, ndir);
    if (VectorNormalize(ndir) < 1e-6f) return 0;

    float closest_t = max_dist;
    for (uint32_t i = 0; i < s_brushCount; i++) {
        if ((s_brushes[i].contents & 1u) == 0 && (s_brushes[i].contents & 2u) == 0) continue;
        float t = 0.0f;
        float n[3] = {0, 0, 0};
        if (RayIntersectsBrushAABB(start, ndir, s_brushes[i].mins, s_brushes[i].maxs, closest_t, &t, n)) {
            closest_t = t;
            out_trace->hit = 1;
            out_trace->entity_num = ENTITYNUM_WORLD;
            out_trace->fraction = t / max_dist;
            out_trace->hit_pos[0] = start[0] + ndir[0] * t;
            out_trace->hit_pos[1] = start[1] + ndir[1] * t;
            out_trace->hit_pos[2] = start[2] + ndir[2] * t;
            VectorCopy(n, out_trace->hit_normal);
        }
    }
    return out_trace->hit;
}

int CM_ResolvePlayerMovement(float pos[3], const float radius, const float height, float vel[3], float delta_time) {
    if (!pos || !vel || delta_time <= 0.0f) return 0;

    pos[0] += vel[0] * delta_time;
    pos[1] += vel[1] * delta_time;
    pos[2] += vel[2] * delta_time;

    if (pos[2] < 0.0f) {
        pos[2] = 0.0f;
        if (vel[2] < 0.0f) vel[2] = 0.0f;
    }

    if (!s_mapInitialized || s_brushCount == 0) return 0;

    int collided = 0;
    for (uint32_t i = 0; i < s_brushCount; i++) {
        const BO1LoadedBrush* b = &s_brushes[i];
        if ((b->contents & 1u) == 0) continue; // Apenas paredes/pilares sólidos

        // Verificar sobreposição vertical
        if (pos[2] + height <= b->mins[2] || pos[2] >= b->maxs[2]) continue;

        float closest_x = fmaxf(b->mins[0], fminf(pos[0], b->maxs[0]));
        float closest_y = fmaxf(b->mins[1], fminf(pos[1], b->maxs[1]));
        float dx = pos[0] - closest_x;
        float dy = pos[1] - closest_y;
        float dist_sq = dx * dx + dy * dy;

        if (dist_sq < radius * radius) {
            collided = 1;
            if (dist_sq > 1e-6f) {
                float dist = sqrtf(dist_sq);
                float push = radius - dist;
                float nx = dx / dist;
                float ny = dy / dist;
                pos[0] += nx * push;
                pos[1] += ny * push;
            } else {
                // Centro dentro da AABB: empurrar para a face X ou Y mais próxima
                float px_min = fabsf(pos[0] - b->mins[0]);
                float px_max = fabsf(b->maxs[0] - pos[0]);
                float py_min = fabsf(pos[1] - b->mins[1]);
                float py_max = fabsf(b->maxs[1] - pos[1]);
                float best = px_min;
                int face = 0;
                if (px_max < best) { best = px_max; face = 1; }
                if (py_min < best) { best = py_min; face = 2; }
                if (py_max < best) { face = 3; }

                if (face == 0) pos[0] = b->mins[0] - radius;
                else if (face == 1) pos[0] = b->maxs[0] + radius;
                else if (face == 2) pos[1] = b->mins[1] - radius;
                else pos[1] = b->maxs[1] + radius;
            }
        }
    }
    return collided;
}

// ============================================================================
// Gerador Completo de FastFile Sintético de Mapa, Entidades & Assets (Fase 9)
// ============================================================================

typedef struct {
    uint8_t* buf;
    size_t cap;
    size_t off;
    uint32_t count;
} StreamBuilder;

static int SB_AppendAsset(StreamBuilder* sb, XAssetType type, const char* name, const void* data, uint32_t psize) {
    size_t need = sizeof(uint32_t) + 64u + sizeof(uint32_t) + psize;
    if (sb->off + need > sb->cap) return 0;

    uint32_t t = (uint32_t)type;
    memcpy(sb->buf + sb->off, &t, sizeof(uint32_t)); sb->off += sizeof(uint32_t);
    char nbuf[64];
    memset(nbuf, 0, sizeof(nbuf));
    strncpy(nbuf, name, 63);
    memcpy(sb->buf + sb->off, nbuf, 64); sb->off += 64;
    memcpy(sb->buf + sb->off, &psize, sizeof(uint32_t)); sb->off += sizeof(uint32_t);
    memcpy(sb->buf + sb->off, data, psize); sb->off += psize;
    sb->count++;
    return 1;
}

int DB_CreateSyntheticMapFastFile(const char* output_path, const char* zone_name, int enable_zlib) {
    if (!output_path || !zone_name) return 0;

    const size_t cap = 256u * 1024u;
    uint8_t* stream = (uint8_t*)malloc(cap);
    if (!stream) return 0;

    StreamBuilder sb;
    sb.buf = stream;
    sb.cap = cap;
    sb.off = sizeof(uint32_t);
    sb.count = 0;

    uint8_t tmp[32768];
    size_t len = 0;

    // 1. Texturas RGBA8 (16x16 sintéticas independentes)
    len = AssetBuild_ProceduralTextureRGBA8(16, 16, 0xFF4A4E54, 0xFF34383E, tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_IMAGE, "images/bunker_concrete", tmp, (uint32_t)len);

    len = AssetBuild_ProceduralTextureRGBA8(16, 16, 0xFF3B6638, 0xFF284826, tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_IMAGE, "images/zombie_skin_synth", tmp, (uint32_t)len);

    len = AssetBuild_ProceduralTextureRGBA8(16, 16, 0xFF22AAEE, 0xFF116699, tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_IMAGE, "images/crate_metal_synth", tmp, (uint32_t)len);

    len = AssetBuild_ProceduralTextureRGBA8(16, 16, 0xFF22CC44, 0xFF107722, tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_IMAGE, "images/perk_glass_synth", tmp, (uint32_t)len);

    len = AssetBuild_ProceduralTextureRGBA8(16, 16, 0xFFCC8822, 0xFF443311, tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_IMAGE, "images/door_hazard_synth", tmp, (uint32_t)len);

    len = AssetBuild_ProceduralTextureRGBA8(16, 16, 0xFF707580, 0xFF383C44, tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_IMAGE, "images/weapon_steel_synth", tmp, (uint32_t)len);

    // Assets base compatíveis com manifesto Fase 7
    const char* raw_gsc = "main() { level.zombie_round = 1; level.independent_mode = 1; }";
    const char* str_perks = "id,name,cost\n1,Juggernog,2500\n2,SpeedCola,3000\n3,QuickRevive,1500";
    SB_AppendAsset(&sb, ASSET_TYPE_RAWFILE, "scripts/sp/mod_init.gsc", raw_gsc, (uint32_t)strlen(raw_gsc) + 1);
    SB_AppendAsset(&sb, ASSET_TYPE_STRINGTABLE, "stringtables/zombie_perks.csv", str_perks, (uint32_t)strlen(str_perks) + 1);
    SB_AppendAsset(&sb, ASSET_TYPE_IMAGE, "images/zombie_diffuse", tmp, (uint32_t)len);

    // 2. Materiais ligados às texturas
    len = AssetBuild_MaterialBlob(TECH_LIT_TEXTURED, 0xFFFFFFFF, 16.0f, "images/bunker_concrete", tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_MATERIAL, "mc/mtl_bunker_wall", tmp, (uint32_t)len);

    len = AssetBuild_MaterialBlob(TECH_ZOMBIE_ORGANIC, 0xFF44AA44, 8.0f, "images/zombie_skin_synth", tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_MATERIAL, "mc/mtl_zombie_prototype", tmp, (uint32_t)len);

    len = AssetBuild_MaterialBlob(TECH_LIT_TEXTURED, 0xFFFFCC55, 32.0f, "images/crate_metal_synth", tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_MATERIAL, "mc/mtl_supply_crate", tmp, (uint32_t)len);

    len = AssetBuild_MaterialBlob(TECH_EMISSIVE, 0xFF33EE55, 64.0f, "images/perk_glass_synth", tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_MATERIAL, "mc/mtl_perk_vending", tmp, (uint32_t)len);

    len = AssetBuild_MaterialBlob(TECH_LIT_TEXTURED, 0xFFEEAA33, 24.0f, "images/door_hazard_synth", tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_MATERIAL, "mc/mtl_door_barricade", tmp, (uint32_t)len);

    len = AssetBuild_MaterialBlob(TECH_LIT_TEXTURED, 0xFFCCCCCC, 48.0f, "images/weapon_steel_synth", tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_MATERIAL, "mc/mtl_weapon_proto", tmp, (uint32_t)len);

    // 3. Modelos 3D (XModel) ligados aos materiais
    len = AssetBuild_HumanoidModelBlob(1.0f, 0xFF336644, 0xFF669966, "mc/mtl_zombie_prototype", tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_XMODEL, "xmodel/zombie_walker_synth", tmp, (uint32_t)len);

    float crate_min[3] = { -28.0f, -28.0f, 0.0f };
    float crate_max[3] = {  28.0f,  28.0f, 52.0f };
    len = AssetBuild_BoxModelBlob(crate_min, crate_max, 0xFFFFAA33, "mc/mtl_supply_crate", tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_XMODEL, "xmodel/supply_crate_synth", tmp, (uint32_t)len);

    float perk_min[3] = { -20.0f, -20.0f, 0.0f };
    float perk_max[3] = {  20.0f,  20.0f, 88.0f };
    len = AssetBuild_BoxModelBlob(perk_min, perk_max, 0xFF22DD44, "mc/mtl_perk_vending", tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_XMODEL, "xmodel/perk_machine_synth", tmp, (uint32_t)len);

    float door_min[3] = { -16.0f, -48.0f, 0.0f };
    float door_max[3] = {  16.0f,  48.0f, 96.0f };
    len = AssetBuild_BoxModelBlob(door_min, door_max, 0xFFDD8822, "mc/mtl_door_barricade", tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_XMODEL, "xmodel/door_barricade_synth", tmp, (uint32_t)len);

    float wpn_min[3] = { 12.0f, -12.0f, -10.0f };
    float wpn_max[3] = { 34.0f,  -6.0f,  -4.0f };
    len = AssetBuild_BoxModelBlob(wpn_min, wpn_max, 0xFF9AA2B0, "mc/mtl_weapon_proto", tmp, sizeof(tmp));
    SB_AppendAsset(&sb, ASSET_TYPE_XMODEL, "xmodel/weapon_viewmodel_synth", tmp, (uint32_t)len);

    // 4. GameWorld + ClipMap (6 brushes = 36 cplane_s)
    BO1MapBrushBinary brushes[6];
    memset(brushes, 0, sizeof(brushes));
    brushes[0] = { { -600, -600, -16 }, { 1600, 1600, 0 }, 2, 0xFF2A2E35, "mc/mtl_bunker_wall" };
    brushes[1] = { { -620, 1580, 0 }, { 1620, 1620, 220 }, 1, 0xFF555B66, "mc/mtl_bunker_wall" };
    brushes[2] = { { -620, -620, 0 }, { 1620, -580, 220 }, 1, 0xFF555B66, "mc/mtl_bunker_wall" };
    brushes[3] = { { -620, -600, 0 }, { -580, 1600, 220 }, 1, 0xFF555B66, "mc/mtl_bunker_wall" };
    brushes[4] = { { 1580, -600, 0 }, { 1620, 1600, 220 }, 1, 0xFF555B66, "mc/mtl_bunker_wall" };
    brushes[5] = { { 120, 120, 0 }, { 180, 180, 160 }, 1, 0xFF707885, "mc/mtl_supply_crate" };

    char gw_name[64], clip_name[64], ents_name[64];
    snprintf(gw_name, sizeof(gw_name), "maps/%s.d3dbsp", zone_name);
    snprintf(clip_name, sizeof(clip_name), "clip/%s.clip", zone_name);
    snprintf(ents_name, sizeof(ents_name), "maps/%s.ents", zone_name);

    BO1MapWorldHeader gw_hdr;
    memset(&gw_hdr, 0, sizeof(gw_hdr));
    gw_hdr.magic = MAP_MAGIC_GWSP;
    gw_hdr.brush_count = 6;
    gw_hdr.spawn_origin[0] = 0.0f;
    gw_hdr.spawn_origin[1] = 0.0f;
    gw_hdr.spawn_origin[2] = 0.0f;
    strncpy(gw_hdr.zone_name, zone_name, 47);

    memcpy(tmp, &gw_hdr, sizeof(gw_hdr));
    memcpy(tmp + sizeof(gw_hdr), brushes, sizeof(brushes));
    SB_AppendAsset(&sb, ASSET_TYPE_GAMEWORLD_SP, gw_name, tmp, (uint32_t)(sizeof(gw_hdr) + sizeof(brushes)));

    BO1ClipMapHeader clip_hdr;
    clip_hdr.magic = MAP_MAGIC_CLIP;
    clip_hdr.brush_count = 6;
    clip_hdr.plane_count = 36;
    SB_AppendAsset(&sb, ASSET_TYPE_CLIPMAP_SP, clip_name, &clip_hdr, sizeof(clip_hdr));

    // 5. MAP_ENTS: Zonas, Portas, Spawners e Props 3D definidos pelo mapa
    BO1MapEntsHeader ehdr = { MAP_MAGIC_ENTS, 3, 2, 4, 4 };
    BO1MapZoneBinary zones[3];
    memset(zones, 0, sizeof(zones));
    zones[0] = { 0, "start_foyer",  { -600, -600, -64 }, {  600,  600, 300 }, 1 };
    zones[1] = { 1, "east_wing",    {  600, -600, -64 }, { 1600,  600, 300 }, 0 };
    zones[2] = { 2, "reactor_hall", { -600,  600, -64 }, { 1600, 1600, 300 }, 0 };

    BO1MapDoorBinary doors[2];
    memset(doors, 0, sizeof(doors));
    snprintf(doors[0].targetname, 47, "door_east_wing");
    doors[0].zone_a = 0; doors[0].zone_b = 1; doors[0].cost = 750;
    doors[0].position[0] = 600.0f; doors[0].position[1] = 0.0f; doors[0].position[2] = 0.0f;
    snprintf(doors[0].model_name, 63, "xmodel/door_barricade_synth");

    snprintf(doors[1].targetname, 47, "door_reactor_hall");
    doors[1].zone_a = 1; doors[1].zone_b = 2; doors[1].cost = 1250;
    doors[1].position[0] = 900.0f; doors[1].position[1] = 600.0f; doors[1].position[2] = 0.0f;
    snprintf(doors[1].model_name, 63, "xmodel/door_barricade_synth");

    BO1MapSpawnerBinary spawners[4] = {
        { 0, { -420.0f,  350.0f, 0.0f }, 1 },
        { 0, {  420.0f, -350.0f, 0.0f }, 1 },
        { 1, { 1100.0f,  250.0f, 0.0f }, 1 },
        { 2, { 1200.0f, 1200.0f, 0.0f }, 0 }
    };

    BO1MapPropBinary props[4];
    memset(props, 0, sizeof(props));
    props[0] = { ET_PERK_MACHINE, "perk_vending", "jugg_machine", 1, 2500, (int32_t)PERK_JUGGERNOG, { 850.0f, -200.0f, 0.0f }, "xmodel/perk_machine_synth" };
    props[1] = { ET_PERK_MACHINE, "perk_vending", "speed_machine", 2, 3000, (int32_t)PERK_SPEED_COLA, { 1050.0f, 950.0f, 0.0f }, "xmodel/perk_machine_synth" };
    props[2] = { ET_WEAPON_PICKUP, "weapon_wallbuy", "wallbuy_mp40", 0, 1200, 1, { 200.0f, 250.0f, 0.0f }, "xmodel/supply_crate_synth" };
    props[3] = { ET_WEAPON_PICKUP, "weapon_wallbuy", "wallbuy_shotgun", 1, 1500, 2, { 950.0f, 120.0f, 0.0f }, "xmodel/supply_crate_synth" };

    size_t eoff = 0;
    memcpy(tmp + eoff, &ehdr, sizeof(ehdr)); eoff += sizeof(ehdr);
    memcpy(tmp + eoff, zones, sizeof(zones)); eoff += sizeof(zones);
    memcpy(tmp + eoff, doors, sizeof(doors)); eoff += sizeof(doors);
    memcpy(tmp + eoff, spawners, sizeof(spawners)); eoff += sizeof(spawners);
    memcpy(tmp + eoff, props, sizeof(props)); eoff += sizeof(props);
    SB_AppendAsset(&sb, ASSET_TYPE_MAP_ENTS, ents_name, tmp, (uint32_t)eoff);

    memcpy(stream, &sb.count, sizeof(uint32_t));
    int ok = DB_CreateSyntheticFastFileEx(output_path, zone_name, enable_zlib, stream, (uint32_t)sb.off);
    free(stream);
    return ok;
}
