#include "bo1_ios_import.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <errno.h>

static char s_docsDir[256] = "";

static int EnsureDirectoryExists(const char* path) {
    if (!path || !path[0]) return 0;
    if (mkdir(path, 0755) == 0 || errno == EEXIST) return 1;
    return 0;
}

static void CopySafeStr(char* dst, size_t dst_size, const char* src) {
    if (!dst || dst_size == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, dst_size, "%s", src);
}

static void PopulateProtectionAndDecompression(const FastFileValidationResult* vres, BO1ImportedFileInfo* out_info) {
    if (!vres || !out_info) return;

    if (vres->variant == FF_VARIANT_IWFF_SIGNED) {
        if (vres->is_encrypted_or_signed || vres->status == FF_ERR_ENCRYPTED_OR_SIGNED) {
            CopySafeStr(out_info->protection_type, sizeof(out_info->protection_type),
                        "Assinado/Cifrado (IWff0100 RSA/Salsa20)");
        } else {
            CopySafeStr(out_info->protection_type, sizeof(out_info->protection_type),
                        "IWff0100 (zlib plano sem cifra externa)");
        }
    } else if (vres->variant == FF_VARIANT_IWFF_UNSIGNED) {
        CopySafeStr(out_info->protection_type, sizeof(out_info->protection_type),
                    "Sem assinatura (IWffu100)");
    } else if (vres->variant == FF_VARIANT_TAFF_SYNTHETIC) {
        if (vres->flags & FF_FLAG_HAS_CRC32) {
            CopySafeStr(out_info->protection_type, sizeof(out_info->protection_type),
                        "Sintetico TAff (CRC32, sem criptografia)");
        } else {
            CopySafeStr(out_info->protection_type, sizeof(out_info->protection_type),
                        "Sintetico TAff (sem criptografia)");
        }
    } else {
        CopySafeStr(out_info->protection_type, sizeof(out_info->protection_type),
                    "Desconhecida / Nao suportada");
    }

    if (vres->status == FF_VALID_OK) {
        if (vres->variant == FF_VARIANT_IWFF_SIGNED || vres->variant == FF_VARIANT_IWFF_UNSIGNED) {
            out_info->decompressed_ok = 1;
            snprintf(out_info->decompression_status, sizeof(out_info->decompression_status),
                     "ZLIB OK (%u B -> %u B)",
                     vres->compressed_size, vres->uncompressed_size);
        } else if (vres->is_compressed) {
            out_info->decompressed_ok = 1;
            snprintf(out_info->decompression_status, sizeof(out_info->decompression_status),
                     "ZLIB TAff (%u B -> %u B)",
                     vres->compressed_size, vres->uncompressed_size);
        } else {
            out_info->decompressed_ok = 1;
            snprintf(out_info->decompression_status, sizeof(out_info->decompression_status),
                     "RAW sem compressao (%u B)", vres->uncompressed_size);
        }
    } else if (vres->status == FF_ERR_ENCRYPTED_OR_SIGNED) {
        out_info->decompressed_ok = 0;
        CopySafeStr(out_info->decompression_status, sizeof(out_info->decompression_status),
                    "Bloqueada (0x0C nao eh stream zlib plano)");
    } else if (vres->status == FF_ERR_DECOMPRESS_FAIL) {
        out_info->decompressed_ok = 0;
        CopySafeStr(out_info->decompression_status, sizeof(out_info->decompression_status),
                    "Falha na descompressao ZLIB");
    } else if (vres->status == FF_ERR_UNSUPPORTED_ENDIAN) {
        out_info->decompressed_ok = 0;
        CopySafeStr(out_info->decompression_status, sizeof(out_info->decompression_status),
                    "Nao executada (Big-Endian console)");
    } else {
        out_info->decompressed_ok = 0;
        CopySafeStr(out_info->decompression_status, sizeof(out_info->decompression_status),
                    "Nao executada");
    }

    switch (vres->status) {
        case FF_VALID_OK:
            CopySafeStr(out_info->validation_label, sizeof(out_info->validation_label),
                        "VALIDADO (AGUARDANDO CARGA)");
            break;
        case FF_ERR_ENCRYPTED_OR_SIGNED:
            CopySafeStr(out_info->validation_label, sizeof(out_info->validation_label),
                        "REJEITADO (CIFRADO / ASSINADO)");
            break;
        case FF_ERR_UNSUPPORTED_ENDIAN:
            CopySafeStr(out_info->validation_label, sizeof(out_info->validation_label),
                        "REJEITADO (BIG-ENDIAN)");
            break;
        case FF_ERR_UNSUPPORTED_VERSION:
            CopySafeStr(out_info->validation_label, sizeof(out_info->validation_label),
                        "REJEITADO (VERSAO INCOMPATIVEL)");
            break;
        case FF_ERR_BAD_MAGIC:
            CopySafeStr(out_info->validation_label, sizeof(out_info->validation_label),
                        "REJEITADO (MAGIC INVALIDO)");
            break;
        case FF_ERR_DECOMPRESS_FAIL:
            CopySafeStr(out_info->validation_label, sizeof(out_info->validation_label),
                        "REJEITADO (FALHA ZLIB)");
            break;
        case FF_ERR_CRC_MISMATCH:
            CopySafeStr(out_info->validation_label, sizeof(out_info->validation_label),
                        "REJEITADO (CRC32 INVALIDO)");
            break;
        case FF_ERR_BOUNDS_OVERFLOW:
            CopySafeStr(out_info->validation_label, sizeof(out_info->validation_label),
                        "REJEITADO (ESTRUTURA INVALIDA)");
            break;
        case FF_ERR_NOT_FOUND:
            CopySafeStr(out_info->validation_label, sizeof(out_info->validation_label),
                        "ARQUIVO NAO ENCONTRADO");
            break;
        default:
            CopySafeStr(out_info->validation_label, sizeof(out_info->validation_label),
                        "REJEITADO (ERRO I/O)");
            break;
    }
}

void Import_SetDocumentsDirectory(const char* docs_dir) {
    if (!docs_dir) {
        s_docsDir[0] = '\0';
        return;
    }
    CopySafeStr(s_docsDir, sizeof(s_docsDir), docs_dir);
}

void Import_GetZoneDirectory(char* out_dir, size_t max_len) {
    if (!out_dir || max_len == 0) return;
    if (s_docsDir[0]) {
        snprintf(out_dir, max_len, "%s/zone", s_docsDir);
    } else {
        snprintf(out_dir, max_len, "zone");
    }
}

int Import_InspectFastFile(const char* filepath, BO1ImportedFileInfo* out_info) {
    if (!out_info) return 0;
    memset(out_info, 0, sizeof(BO1ImportedFileInfo));
    if (!filepath || !filepath[0]) return 0;

    CopySafeStr(out_info->filepath, sizeof(out_info->filepath), filepath);
    const char* slash = strrchr(filepath, '/');
    CopySafeStr(out_info->filename, sizeof(out_info->filename), slash ? (slash + 1) : filepath);

    FastFileValidationResult vres;
    int valid = DB_ValidateFastFileHeader(filepath, &vres);

    out_info->file_size = vres.file_size;
    out_info->magic = vres.magic;
    if (vres.magic_str[0] != '\0') {
        CopySafeStr(out_info->magic_str, sizeof(out_info->magic_str), vres.magic_str);
    } else if (vres.magic != 0) {
        snprintf(out_info->magic_str, sizeof(out_info->magic_str), "0x%08X", vres.magic);
    } else {
        CopySafeStr(out_info->magic_str, sizeof(out_info->magic_str), "N/A");
    }

    out_info->variant = vres.variant;
    out_info->version = vres.version;
    out_info->validation_status = vres.status;
    out_info->compressed_size = vres.compressed_size;
    out_info->uncompressed_size = vres.uncompressed_size;
    out_info->xfile_size = vres.xfile_size;
    out_info->asset_count = vres.asset_count;
    out_info->loaded_asset_count = 0; // Nunca marcar como carregado apenas pela validacao de cabecalho
    out_info->script_string_count = vres.script_string_count;
    out_info->depend_count = vres.depend_count;
    out_info->valid_header = valid;
    out_info->is_synthetic = vres.is_synthetic;
    out_info->is_compressed = vres.is_compressed;
    out_info->is_encrypted_or_signed = vres.is_encrypted_or_signed;
    out_info->loaded_into_engine = 0;

    PopulateProtectionAndDecompression(&vres, out_info);
    CopySafeStr(out_info->status_message, sizeof(out_info->status_message), vres.message);
    return valid;
}

void Import_ApplyLoadOutcome(BO1ImportedFileInfo* info, int load_ok,
                             const FastFileStatus* ff_status, const char* detail_msg) {
    if (!info) return;

    if (ff_status) {
        if (ff_status->zone_asset_count > 0) {
            info->asset_count = ff_status->zone_asset_count;
        }
        info->loaded_asset_count = ff_status->asset_count;
        if (ff_status->uncompressed_bytes > 0) {
            info->uncompressed_size = (uint32_t)ff_status->uncompressed_bytes;
        }
        if (ff_status->validation_status != FF_VALID_OK) {
            info->validation_status = ff_status->validation_status;
        }
    }

    if (load_ok && info->valid_header && (!ff_status || (ff_status->loaded && ff_status->asset_count > 0))) {
        info->loaded_into_engine = 1;
        CopySafeStr(info->validation_label, sizeof(info->validation_label), "VALIDADO E CARREGADO");
        if (detail_msg && detail_msg[0]) {
            CopySafeStr(info->status_message, sizeof(info->status_message), detail_msg);
        }
    } else {
        info->loaded_into_engine = 0;
        if (info->valid_header) {
            CopySafeStr(info->validation_label, sizeof(info->validation_label),
                        "CABECALHO OK (NAO CARREGADO)");
        }
        if (detail_msg && detail_msg[0]) {
            CopySafeStr(info->status_message, sizeof(info->status_message), detail_msg);
        } else if (info->valid_header && info->loaded_asset_count == 0) {
            snprintf(info->status_message, sizeof(info->status_message),
                     "Cabecalho %s v%u reconhecido (%u assets declarados), mas 0 assets decodificaveis para o motor.",
                     info->magic_str, info->version, info->asset_count);
        }
    }
}

int Import_CopyLegitimateFastFile(const char* src_filepath, const char* target_filename, BO1ImportedFileInfo* out_info) {
    BO1ImportedFileInfo check;
    if (!Import_InspectFastFile(src_filepath, &check)) {
        if (out_info) *out_info = check;
        fprintf(stderr, "[BO1 IMPORT] Importacao recusada para \"%s\": %s\n",
                src_filepath ? src_filepath : "(null)", check.status_message);
        return 0;
    }

    if (s_docsDir[0]) {
        EnsureDirectoryExists(s_docsDir);
    }
    char zone_dir[320];
    Import_GetZoneDirectory(zone_dir, sizeof(zone_dir));
    if (!EnsureDirectoryExists(zone_dir)) {
        if (out_info) *out_info = check;
        return 0;
    }

    const char* name = (target_filename && target_filename[0]) ? target_filename : check.filename;
    char dst_path[512];
    snprintf(dst_path, sizeof(dst_path), "%s/%s", zone_dir, name);

    FILE* in = fopen(src_filepath, "rb");
    if (!in) {
        if (out_info) *out_info = check;
        return 0;
    }
    FILE* out = fopen(dst_path, "wb");
    if (!out) {
        fclose(in);
        if (out_info) *out_info = check;
        return 0;
    }

    uint8_t buf[16384];
    size_t n = 0;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            fclose(in);
            fclose(out);
            if (out_info) *out_info = check;
            return 0;
        }
    }
    fclose(in);
    fclose(out);

    printf("[BO1 IMPORT] FastFile validado copiado para \"%s\" (%u bytes).\n", dst_path, check.file_size);
    return Import_InspectFastFile(dst_path, out_info ? out_info : &check);
}

uint32_t Import_ScanZoneDirectory(BO1ImportedFileInfo* out_list, uint32_t max_items) {
    char zone_dir[320];
    Import_GetZoneDirectory(zone_dir, sizeof(zone_dir));

    DIR* dir = opendir(zone_dir);
    if (!dir) return 0;

    uint32_t found = 0;
    struct dirent* ent = nullptr;
    while ((ent = readdir(dir)) != nullptr) {
        size_t len = strlen(ent->d_name);
        if (len > 3 && strcmp(ent->d_name + len - 3, ".ff") == 0) {
            char full[512];
            snprintf(full, sizeof(full), "%s/%s", zone_dir, ent->d_name);
            BO1ImportedFileInfo info;
            Import_InspectFastFile(full, &info);
            if (out_list && found < max_items) {
                out_list[found] = info;
            }
            found++;
        }
    }
    closedir(dir);
    return found;
}
