#pragma once

#include "bo1_fastfile.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Asset & Dependency Manager (Fase 8)
// Auditoria de dependências + grafo de referências cruzadas sem assets proprietários
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_DEP_RULES 32

typedef struct {
    XAssetType type;
    char name[64];
    int32_t required;
    int32_t resolved;
} BO1AssetDependency;

typedef struct {
    char zone_name[64];
    uint32_t total_dependencies;
    uint32_t resolved_count;
    uint32_t missing_required_count;
    uint32_t missing_optional_count;
    uint32_t ref_resolved_count;
    uint32_t ref_missing_count;
    uint32_t ref_cycle_count;
    int32_t ready_for_gameplay;
} BO1AssetAuditReport;

void Assets_Init(void);
void Assets_Shutdown(void);

void Assets_ClearManifest(void);
int  Assets_AddDependency(XAssetType type, const char* name, int32_t required);
void Assets_ConfigureZoneManifest(const char* zone_name);

// Carrega FastFile (se existir no dispositivo) e audita todas as dependências + referências cruzadas
BO1AssetAuditReport Assets_LoadAndAuditZone(const char* zone_name, const char* fastfile_path);
BO1AssetAuditReport Assets_AuditCurrent(const char* zone_name);
const BO1AssetDependency* Assets_GetDependencies(uint32_t* out_count);

#ifdef __cplusplus
}
#endif
