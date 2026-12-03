#include "bo1_assets.h"
#include "bo1_events.h"
#include <stdio.h>
#include <string.h>

static BO1AssetDependency s_deps[MAX_DEP_RULES];
static uint32_t s_depCount = 0;
static int s_assetsInitialized = 0;

void Assets_Init(void) {
    memset(s_deps, 0, sizeof(s_deps));
    s_depCount = 0;
    s_assetsInitialized = 1;
    printf("[BO1 ASSETS] Gerenciador de dependencias de assets inicializado.\n");
}

void Assets_Shutdown(void) {
    s_depCount = 0;
    s_assetsInitialized = 0;
    printf("[BO1 ASSETS] Gerenciador de dependencias finalizado.\n");
}

void Assets_ClearManifest(void) {
    memset(s_deps, 0, sizeof(s_deps));
    s_depCount = 0;
}

int Assets_AddDependency(XAssetType type, const char* name, int32_t required) {
    if (!s_assetsInitialized || s_depCount >= MAX_DEP_RULES || !name) return 0;
    BO1AssetDependency* dep = &s_deps[s_depCount++];
    memset(dep, 0, sizeof(BO1AssetDependency));
    dep->type = type;
    strncpy(dep->name, name, sizeof(dep->name) - 1);
    dep->required = required;
    dep->resolved = 0;
    return 1;
}

void Assets_ConfigureZoneManifest(const char* zone_name) {
    Assets_ClearManifest();

    Assets_AddDependency(ASSET_TYPE_RAWFILE, "scripts/sp/mod_init.gsc", 1);
    Assets_AddDependency(ASSET_TYPE_MATERIAL, "mc/mtl_zombie_prototype", 1);
    Assets_AddDependency(ASSET_TYPE_IMAGE, "images/zombie_diffuse", 1);
    Assets_AddDependency(ASSET_TYPE_STRINGTABLE, "stringtables/zombie_perks.csv", 1);

    if (zone_name && strcmp(zone_name, "zombie_theater") == 0) {
        Assets_AddDependency(ASSET_TYPE_SOUND, "sound/ambience_theater_wind", 0);
    }
}

BO1AssetAuditReport Assets_AuditCurrent(const char* zone_name) {
    BO1AssetAuditReport rep;
    memset(&rep, 0, sizeof(rep));
    if (zone_name) strncpy(rep.zone_name, zone_name, sizeof(rep.zone_name) - 1);
    rep.total_dependencies = s_depCount;

    XAssetEntry dummy;
    for (uint32_t i = 0; i < s_depCount; i++) {
        if (DB_FindXAsset(s_deps[i].type, s_deps[i].name, &dummy)) {
            s_deps[i].resolved = 1;
            rep.resolved_count++;
        } else {
            s_deps[i].resolved = 0;
            if (s_deps[i].required) {
                rep.missing_required_count++;
            } else {
                rep.missing_optional_count++;
            }
            Evt_Emit(EVT_ASSET_MISSING, -1, -1, (int32_t)s_deps[i].type,
                     s_deps[i].required, 0.0f, s_deps[i].name);
        }
    }

    DB_ResolveDependencies(&rep.ref_resolved_count, &rep.ref_missing_count, &rep.ref_cycle_count);
    rep.ready_for_gameplay = (rep.missing_required_count == 0 && rep.ref_cycle_count == 0) ? 1 : 0;
    return rep;
}

BO1AssetAuditReport Assets_LoadAndAuditZone(const char* zone_name, const char* fastfile_path) {
    Assets_ConfigureZoneManifest(zone_name);

    FastFileStatus ff_stat;
    memset(&ff_stat, 0, sizeof(ff_stat));
    int ff_loaded = 0;
    if (fastfile_path && fastfile_path[0]) {
        ff_loaded = DB_LoadFastFile(fastfile_path, &ff_stat);
    }

    BO1AssetAuditReport rep = Assets_AuditCurrent(zone_name);
    if (!ff_loaded || !ff_stat.loaded || ff_stat.asset_count == 0) {
        rep.ready_for_gameplay = 0;
    }
    printf("[BO1 ASSETS] Auditoria Zona \"%s\": %u/%u resolvidos (Obrig faltando: %u, Opc faltando: %u, Refs: %u ok / %u falhas, ff_loaded=%d).\n",
           rep.zone_name, rep.resolved_count, rep.total_dependencies,
           rep.missing_required_count, rep.missing_optional_count,
           rep.ref_resolved_count, rep.ref_missing_count, ff_loaded);
    return rep;
}

const BO1AssetDependency* Assets_GetDependencies(uint32_t* out_count) {
    if (out_count) *out_count = s_depCount;
    return s_deps;
}
