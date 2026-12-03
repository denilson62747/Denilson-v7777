#pragma once

#include "bo1_fastfile.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Legal User FastFile Importer (iOS Files Integration)
// Permite inspecionar e importar arquivos .ff legalmente obtidos pelo usuário
// sem distribuir nenhum dado proprietário no pacote do aplicativo.
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_IMPORTED_ZONES 16

typedef struct {
    char filename[64];
    char filepath[256];
    uint32_t file_size;
    uint32_t magic;
    char magic_str[12];
    FastFileVariant variant;
    uint32_t version;
    FFValidationStatus validation_status;
    uint32_t compressed_size;
    uint32_t uncompressed_size;
    uint32_t xfile_size;
    uint32_t asset_count;
    uint32_t loaded_asset_count;
    uint32_t script_string_count;
    uint32_t depend_count;
    int valid_header;
    int decompressed_ok;
    int is_synthetic;
    int is_compressed;
    int is_encrypted_or_signed;
    int loaded_into_engine;
    char protection_type[64];
    char decompression_status[64];
    char validation_label[48];
    char status_message[160];
} BO1ImportedFileInfo;

void Import_SetDocumentsDirectory(const char* docs_dir);
void Import_GetZoneDirectory(char* out_dir, size_t max_len);

int  Import_InspectFastFile(const char* filepath, BO1ImportedFileInfo* out_info);
void Import_ApplyLoadOutcome(BO1ImportedFileInfo* info, int load_ok,
                             const FastFileStatus* ff_status, const char* detail_msg);
int  Import_CopyLegitimateFastFile(const char* src_filepath, const char* target_filename, BO1ImportedFileInfo* out_info);
uint32_t Import_ScanZoneDirectory(BO1ImportedFileInfo* out_list, uint32_t max_items);

#ifdef __cplusplus
}
#endif
