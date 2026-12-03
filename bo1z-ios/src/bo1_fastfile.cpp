#include "bo1_fastfile.h"
#include "bo1_memory.h"
#include "bo1_zlib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static XAssetEntry s_assetTable[MAX_FASTFILE_ASSETS];
static uint32_t s_assetCount = 0;
static XAssetRefLink s_refTable[MAX_ASSET_REFS];
static uint32_t s_refCount = 0;
static int s_dbInitialized = 0;
static FastFileStatus s_lastFastFileStatus;

const char* DB_AssetTypeName(XAssetType type) {
    switch (type) {
        case ASSET_TYPE_PHYSPRESET:       return "physpreset";
        case ASSET_TYPE_PHYS_CONSTRAINTS: return "physconstraints";
        case ASSET_TYPE_DESTRUCTIBLEDEF:  return "destructibledef";
        case ASSET_TYPE_XANIMPARTS:       return "xanim";
        case ASSET_TYPE_XMODEL:           return "xmodel";
        case ASSET_TYPE_MATERIAL:         return "material";
        case ASSET_TYPE_TECHNIQUE_SET:    return "techset";
        case ASSET_TYPE_IMAGE:            return "image";
        case ASSET_TYPE_SOUND:            return "sound";
        case ASSET_TYPE_SOUND_PATCH:      return "soundpatch";
        case ASSET_TYPE_CLIPMAP_SP:       return "clipmap_sp";
        case ASSET_TYPE_CLIPMAP_MP:       return "clipmap_mp";
        case ASSET_TYPE_GAMEWORLD_SP:     return "gameworld_sp";
        case ASSET_TYPE_GAMEWORLD_MP:     return "gameworld_mp";
        case ASSET_TYPE_MAP_ENTS:         return "map_ents";
        case ASSET_TYPE_RAWFILE:          return "rawfile";
        case ASSET_TYPE_STRINGTABLE:      return "stringtable";
        default:                          return "unknown";
    }
}

void DB_Init(void) {
    memset((void*)s_assetTable, 0, sizeof(s_assetTable));
    memset((void*)s_refTable, 0, sizeof(s_refTable));
    memset(&s_lastFastFileStatus, 0, sizeof(s_lastFastFileStatus));
    s_assetCount = 0;
    s_refCount = 0;
    s_dbInitialized = 1;
    printf("[BO1 FASTFILE] Asset Database (DB) inicializada (Capacidade: %d assets, %d refs).\n",
           MAX_FASTFILE_ASSETS, MAX_ASSET_REFS);
}

void DB_Shutdown(void) {
    s_assetCount = 0;
    s_refCount = 0;
    s_dbInitialized = 0;
    printf("[BO1 FASTFILE] Asset Database finalizada.\n");
}

uint32_t DB_GetAssetCount(void) {
    return s_assetCount;
}

static int FindAssetIndex(XAssetType type, const char* name) {
    if (!s_dbInitialized || !name) return -1;
    for (uint32_t i = 0; i < s_assetCount; i++) {
        if (s_assetTable[i].type == (uint32_t)type && s_assetTable[i].name != nullptr) {
            if (strcmp(s_assetTable[i].name.get(), name) == 0) {
                return (int)i;
            }
        }
    }
    return -1;
}

int DB_RegisterXAsset(XAssetType type, const char* name, const void* data, uint32_t data_size) {
    if (!s_dbInitialized || !name || s_assetCount >= MAX_FASTFILE_ASSETS) {
        return 0;
    }
    if ((uint32_t)type >= (uint32_t)ASSET_TYPE_COUNT) {
        return 0;
    }

    int existing = FindAssetIndex(type, name);
    if (existing >= 0) {
        if (data && data_size > 0 && data_size <= s_assetTable[existing].data_size && s_assetTable[existing].header != nullptr) {
            memcpy(s_assetTable[existing].header.get(), data, data_size);
        }
        return 1;
    }

    size_t name_len = strlen(name) + 1;
    char* hunk_name = (char*)Hunk_AllocLow((int)name_len, "XAssetName");
    if (!hunk_name) return 0;
    memcpy(hunk_name, name, name_len);

    void* hunk_payload = nullptr;
    if (data && data_size > 0) {
        hunk_payload = Hunk_AllocLow((int)data_size, "XAssetPayload");
        if (!hunk_payload) return 0;
        memcpy(hunk_payload, data, data_size);
    }

    XAssetEntry* entry = &s_assetTable[s_assetCount++];
    entry->type = (uint32_t)type;
    entry->name = hunk_name;
    entry->header = hunk_payload;
    entry->data_size = data_size;
    return 1;
}

int DB_FindXAsset(XAssetType type, const char* name, XAssetEntry* out_entry) {
    int idx = FindAssetIndex(type, name);
    if (idx < 0) return 0;
    if (out_entry) {
        *out_entry = s_assetTable[idx];
    }
    return 1;
}

int DB_AddAssetRef(XAssetType parent_type, const char* parent_name,
                   XAssetType child_type, const char* child_name) {
    if (!s_dbInitialized || !parent_name || !child_name || s_refCount >= MAX_ASSET_REFS) {
        return 0;
    }
    int pidx = FindAssetIndex(parent_type, parent_name);
    if (pidx < 0) return 0;

    // Evitar duplicatas exatas
    for (uint32_t i = 0; i < s_refCount; i++) {
        if (s_refTable[i].parent_idx == (uint32_t)pidx &&
            s_refTable[i].child_type == (uint32_t)child_type &&
            s_refTable[i].child_name != nullptr &&
            strcmp(s_refTable[i].child_name.get(), child_name) == 0) {
            return 1;
        }
    }

    size_t clen = strlen(child_name) + 1;
    char* hunk_cname = (char*)Hunk_AllocLow((int)clen, "XAssetRefName");
    if (!hunk_cname) return 0;
    memcpy(hunk_cname, child_name, clen);

    XAssetRefLink* ref = &s_refTable[s_refCount++];
    ref->parent_idx = (uint32_t)pidx;
    ref->child_type = (uint32_t)child_type;
    ref->child_name = hunk_cname;
    ref->resolved_idx = FindAssetIndex(child_type, child_name);
    return 1;
}

static int HasCycleDFS(uint32_t node_idx, uint8_t* color) {
    if (node_idx >= s_assetCount) return 0;
    if (color[node_idx] == 1) return 1; // Aresta de retorno = ciclo!
    if (color[node_idx] == 2) return 0;

    color[node_idx] = 1;
    for (uint32_t i = 0; i < s_refCount; i++) {
        if (s_refTable[i].parent_idx == node_idx && s_refTable[i].resolved_idx >= 0) {
            if (HasCycleDFS((uint32_t)s_refTable[i].resolved_idx, color)) {
                return 1;
            }
        }
    }
    color[node_idx] = 2;
    return 0;
}

int DB_ResolveDependencies(uint32_t* out_resolved, uint32_t* out_missing, uint32_t* out_cycles) {
    if (!s_dbInitialized) return 0;

    uint32_t resolved = 0;
    uint32_t missing = 0;
    for (uint32_t i = 0; i < s_refCount; i++) {
        const char* cname = s_refTable[i].child_name.get();
        int idx = FindAssetIndex((XAssetType)s_refTable[i].child_type, cname);
        s_refTable[i].resolved_idx = idx;
        if (idx >= 0) resolved++;
        else missing++;
    }

    uint32_t cycles = 0;
    if (s_assetCount > 0) {
        uint8_t* color = (uint8_t*)calloc(s_assetCount, sizeof(uint8_t));
        if (color) {
            for (uint32_t i = 0; i < s_assetCount; i++) {
                if (color[i] == 0 && HasCycleDFS(i, color)) {
                    cycles++;
                }
            }
            free(color);
        }
    }

    if (out_resolved) *out_resolved = resolved;
    if (out_missing) *out_missing = missing;
    if (out_cycles) *out_cycles = cycles;
    return (missing == 0 && cycles == 0) ? 1 : 0;
}

uint32_t DB_GetAssetRefs(XAssetType parent_type, const char* parent_name,
                         XAssetRefInfo* out_refs, uint32_t max_refs) {
    int pidx = FindAssetIndex(parent_type, parent_name);
    if (pidx < 0) return 0;
    uint32_t count = 0;
    for (uint32_t i = 0; i < s_refCount; i++) {
        if (s_refTable[i].parent_idx == (uint32_t)pidx) {
            if (out_refs && count < max_refs) {
                out_refs[count].child_type = (XAssetType)s_refTable[i].child_type;
                memset(out_refs[count].child_name, 0, 64);
                if (s_refTable[i].child_name != nullptr) {
                    strncpy(out_refs[count].child_name, s_refTable[i].child_name.get(), 63);
                }
                out_refs[count].resolved = (s_refTable[i].resolved_idx >= 0) ? 1 : 0;
            }
            count++;
        }
    }
    return count;
}

// ============================================================================
// Helpers para Parsing do Formato Black Ops 1 (T5) PC IWff / XFile
// ============================================================================

static int IsSupportedT5Version(uint32_t ver) {
    return (ver == FASTFILE_IWFF_VER_T5_RETAIL ||
            ver == FASTFILE_IWFF_VER_T5_BETA ||
            ver == FASTFILE_IWFF_VER_T5_ALT);
}

static int IsBigEndianT5Version(uint32_t ver) {
    return (ver == 0xD9010000u || ver == 0xC5010000u || ver == 0xC6010000u);
}

static int ParseAndLoadT5ZoneBuffer(const uint8_t* raw, size_t raw_len,
                                    int register_assets,
                                    uint32_t* out_xfile_size,
                                    uint32_t* out_str_count,
                                    uint32_t* out_dep_count,
                                    uint32_t* out_asset_count,
                                    uint32_t* out_loaded_count) {
    if (!raw || raw_len < sizeof(T5XFileHeader) + sizeof(T5XAssetListHeader)) {
        return 0;
    }

    T5XFileHeader xf;
    memcpy(&xf, raw, sizeof(xf));

    size_t body_avail = raw_len - sizeof(T5XFileHeader);
    uint64_t block_sum = 0;
    for (uint32_t b = 0; b < T5_XFILE_BLOCK_COUNT; b++) {
        block_sum += xf.blockSize[b];
    }
    if (xf.size == 0 || (size_t)xf.size > body_avail || block_sum > (uint64_t)xf.size) {
        return 0;
    }

    size_t off = sizeof(T5XFileHeader);
    T5XAssetListHeader al;
    memcpy(&al, raw + off, sizeof(al));
    off += sizeof(al);

    if (al.stringCount > 65536u || al.dependCount > 4096u || al.assetCount > 65536u) {
        return 0;
    }

    // 1. Validar e percorrer lista de Script Strings
    if (al.stringCount > 0 && al.stringsPtr == 0xFFFFFFFFu) {
        size_t ptr_bytes = (size_t)al.stringCount * sizeof(uint32_t);
        if (ptr_bytes > raw_len - off) return 0;
        size_t ptrs_off = off;
        off += ptr_bytes;

        for (uint32_t i = 0; i < al.stringCount; i++) {
            uint32_t sptr = 0;
            memcpy(&sptr, raw + ptrs_off + i * sizeof(uint32_t), sizeof(uint32_t));
            if (sptr == 0xFFFFFFFFu) {
                size_t end = off;
                while (end < raw_len && raw[end] != '\0') end++;
                if (end >= raw_len) return 0;
                off = end + 1u;
            }
        }
    }

    // 2. Validar e percorrer lista de Dependencias
    if (al.dependCount > 0 && al.dependsPtr == 0xFFFFFFFFu) {
        size_t ptr_bytes = (size_t)al.dependCount * sizeof(uint32_t);
        if (ptr_bytes > raw_len - off) return 0;
        size_t dptrs_off = off;
        off += ptr_bytes;

        for (uint32_t i = 0; i < al.dependCount; i++) {
            uint32_t dptr = 0;
            memcpy(&dptr, raw + dptrs_off + i * sizeof(uint32_t), sizeof(uint32_t));
            if (dptr == 0xFFFFFFFFu) {
                size_t end = off;
                while (end < raw_len && raw[end] != '\0') end++;
                if (end >= raw_len) return 0;
                off = end + 1u;
            }
        }
    }

    // 3. Validar tabela de XAssets ({ uint32_t type, uint32_t headerPtr })
    size_t asset_table_off = off;
    if (al.assetCount > 0 && al.assetsPtr == 0xFFFFFFFFu) {
        size_t entry_bytes = (size_t)al.assetCount * 8u;
        if (entry_bytes > raw_len - off) return 0;
        off += entry_bytes;
    }

    uint32_t loaded_count = 0;
    if (register_assets && al.assetCount > 0 && al.assetsPtr == 0xFFFFFFFFu) {
        for (uint32_t i = 0; i < al.assetCount; i++) {
            uint32_t t5_type = 0;
            uint32_t hdr_ptr = 0;
            memcpy(&t5_type, raw + asset_table_off + i * 8u, sizeof(uint32_t));
            memcpy(&hdr_ptr, raw + asset_table_off + i * 8u + 4u, sizeof(uint32_t));

            // Decodificacao inline segura apenas para T5 RAWFILE (0x24) sequencial;
            // pools complexos de varejo T5 (xmodel/image/clipmap) param com seguranca aqui.
            if (t5_type != T5_ASSET_TYPE_RAWFILE || hdr_ptr != 0xFFFFFFFFu) {
                break;
            }
            if (off + 16u > raw_len) break;

            uint32_t rf_name_ptr = 0;
            int32_t rf_comp_len = 0;
            int32_t rf_len = 0;
            uint32_t rf_buf_ptr = 0;
            memcpy(&rf_name_ptr, raw + off, 4u);
            memcpy(&rf_comp_len, raw + off + 4u, 4u);
            memcpy(&rf_len, raw + off + 8u, 4u);
            memcpy(&rf_buf_ptr, raw + off + 12u, 4u);
            off += 16u;

            if (rf_name_ptr != 0xFFFFFFFFu) break;
            size_t name_end = off;
            while (name_end < raw_len && raw[name_end] != '\0') name_end++;
            if (name_end >= raw_len) break;
            const char* rf_name = (const char*)(raw + off);
            off = name_end + 1u;

            if (rf_buf_ptr == 0xFFFFFFFFu) {
                if (rf_comp_len > 0 && rf_len > 0 && off + 8u <= raw_len) {
                    int32_t def_sz = 0, cmp_sz = 0;
                    memcpy(&def_sz, raw + off, 4u);
                    memcpy(&cmp_sz, raw + off + 4u, 4u);
                    if (def_sz > 0 && def_sz <= (int32_t)MAX_IWFF_PAYLOAD &&
                        cmp_sz > 0 && off + 8u + (size_t)cmp_sz <= raw_len &&
                        BO1_ZlibHasValidHeader(raw + off + 8u, (size_t)cmp_sz)) {
                        uint8_t* rf_out = (uint8_t*)malloc((size_t)def_sz + 1u);
                        size_t rf_out_len = 0;
                        if (rf_out && BO1_ZlibDecompress(raw + off + 8u, (size_t)cmp_sz,
                                                         rf_out, (size_t)def_sz, &rf_out_len)) {
                            rf_out[rf_out_len] = '\0';
                            if (DB_RegisterXAsset(ASSET_TYPE_RAWFILE, rf_name, rf_out, (uint32_t)rf_out_len)) {
                                loaded_count++;
                            }
                            free(rf_out);
                            off += 8u + (size_t)cmp_sz;
                            continue;
                        }
                        free(rf_out);
                    }
                    break;
                } else if (rf_comp_len == 0 && rf_len > 0 && (size_t)rf_len <= raw_len - off) {
                    if (DB_RegisterXAsset(ASSET_TYPE_RAWFILE, rf_name, raw + off, (uint32_t)rf_len)) {
                        loaded_count++;
                    }
                    off += (size_t)rf_len;
                } else if (rf_len == 0) {
                    if (DB_RegisterXAsset(ASSET_TYPE_RAWFILE, rf_name, "", 1u)) {
                        loaded_count++;
                    }
                } else {
                    break;
                }
            }
        }
    }

    if (out_xfile_size) *out_xfile_size = xf.size;
    if (out_str_count) *out_str_count = al.stringCount;
    if (out_dep_count) *out_dep_count = al.dependCount;
    if (out_asset_count) *out_asset_count = al.assetCount;
    if (out_loaded_count) *out_loaded_count = loaded_count;
    return 1;
}

// ============================================================================
// Validação Rígida de Cabeçalhos, Versões e CRC32 (TAff + IWff BO1 PC)
// ============================================================================

int DB_ValidateFastFileHeader(const char* filepath, FastFileValidationResult* out_result) {
    if (!out_result) return 0;
    memset(out_result, 0, sizeof(FastFileValidationResult));

    if (!filepath || !filepath[0]) {
        out_result->status = FF_ERR_NOT_FOUND;
        snprintf(out_result->message, sizeof(out_result->message), "Caminho de FastFile vazio.");
        return 0;
    }

    FILE* fp = fopen(filepath, "rb");
    if (!fp) {
        out_result->status = FF_ERR_NOT_FOUND;
        snprintf(out_result->message, sizeof(out_result->message), "Arquivo nao encontrado.");
        return 0;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        out_result->status = FF_ERR_IO;
        snprintf(out_result->message, sizeof(out_result->message), "Falha ao medir tamanho do arquivo.");
        return 0;
    }
    long fsize_long = ftell(fp);
    rewind(fp);

    if (fsize_long < (long)FASTFILE_IWFF_HEADER_SIZE) {
        fclose(fp);
        out_result->status = FF_ERR_IO;
        out_result->file_size = fsize_long > 0 ? (uint32_t)fsize_long : 0;
        snprintf(out_result->message, sizeof(out_result->message),
                 "Arquivo menor que cabeçalho minimo FastFile (12 bytes).");
        return 0;
    }

    uint32_t file_size = (uint32_t)fsize_long;
    out_result->file_size = file_size;

    uint8_t prefix_bytes[FASTFILE_IWFF_HEADER_SIZE];
    if (fread(prefix_bytes, sizeof(prefix_bytes), 1, fp) != 1) {
        fclose(fp);
        out_result->status = FF_ERR_IO;
        snprintf(out_result->message, sizeof(out_result->message), "Erro ao ler cabecalho binario.");
        return 0;
    }

    uint32_t first_u32_le = 0;
    uint32_t second_u32_le = 0;
    uint32_t iwff_ver_le = 0;
    memcpy(&first_u32_le, prefix_bytes, 4u);
    memcpy(&second_u32_le, prefix_bytes + 4u, 4u);
    memcpy(&iwff_ver_le, prefix_bytes + 8u, 4u);

    // ------------------------------------------------------------------------
    // Ramo 1: Container Black Ops 1 PC ("IWff0100" / "IWffu100" -> 0x66665749)
    // ------------------------------------------------------------------------
    if (first_u32_le == FASTFILE_IWFF_PREFIX_LE) {
        out_result->magic = first_u32_le;
        out_result->version = iwff_ver_le;
        memcpy(out_result->magic_str, prefix_bytes, 8u);
        out_result->magic_str[8] = '\0';

        if (second_u32_le == FASTFILE_IWFF_SUFFIX_SIGNED) {
            out_result->variant = FF_VARIANT_IWFF_SIGNED;
        } else if (second_u32_le == FASTFILE_IWFF_SUFFIX_UNSIGNED) {
            out_result->variant = FF_VARIANT_IWFF_UNSIGNED;
        } else {
            fclose(fp);
            out_result->status = FF_ERR_BAD_MAGIC;
            snprintf(out_result->message, sizeof(out_result->message),
                     "Subtipo IWff desconhecido: \"%s\" (0x%08X 0x%08X).",
                     out_result->magic_str, first_u32_le, second_u32_le);
            return 0;
        }

        if (IsBigEndianT5Version(iwff_ver_le)) {
            fclose(fp);
            out_result->status = FF_ERR_UNSUPPORTED_ENDIAN;
            snprintf(out_result->message, sizeof(out_result->message),
                     "%s Big-Endian (console) nao suportado neste port ARM64/PC.",
                     out_result->magic_str);
            return 0;
        }

        if (!IsSupportedT5Version(iwff_ver_le)) {
            fclose(fp);
            out_result->status = FF_ERR_UNSUPPORTED_VERSION;
            snprintf(out_result->message, sizeof(out_result->message),
                     "Versao %s incompativel: %u (esperado BO1 T5: 473/453/454).",
                     out_result->magic_str, iwff_ver_le);
            return 0;
        }

        uint32_t payload_len = file_size - FASTFILE_IWFF_HEADER_SIZE;
        if (payload_len < 6u || payload_len > MAX_IWFF_PAYLOAD) {
            fclose(fp);
            out_result->status = FF_ERR_BOUNDS_OVERFLOW;
            snprintf(out_result->message, sizeof(out_result->message),
                     "Payload %s fora dos limites (%u bytes).",
                     out_result->magic_str, payload_len);
            return 0;
        }

        uint8_t peek[16];
        size_t peek_len = payload_len < sizeof(peek) ? payload_len : sizeof(peek);
        if (fread(peek, 1, peek_len, fp) != peek_len) {
            fclose(fp);
            out_result->status = FF_ERR_IO;
            snprintf(out_result->message, sizeof(out_result->message), "Erro ao ler inicio do payload IWff.");
            return 0;
        }

        if (!BO1_ZlibHasValidHeader(peek, peek_len)) {
            fclose(fp);
            if (out_result->variant == FF_VARIANT_IWFF_SIGNED) {
                out_result->status = FF_ERR_ENCRYPTED_OR_SIGNED;
                out_result->is_encrypted_or_signed = 1;
                snprintf(out_result->message, sizeof(out_result->message),
                         "%s v%u (assinado/cifrado T5; 0x0C=[%02X %02X %02X %02X], sem zlib plano).",
                         out_result->magic_str, iwff_ver_le,
                         peek_len > 0 ? peek[0] : 0, peek_len > 1 ? peek[1] : 0,
                         peek_len > 2 ? peek[2] : 0, peek_len > 3 ? peek[3] : 0);
            } else {
                out_result->status = FF_ERR_DECOMPRESS_FAIL;
                snprintf(out_result->message, sizeof(out_result->message),
                         "%s v%u sem cabecalho zlib RFC 1950 valido em 0x0C ([%02X %02X]).",
                         out_result->magic_str, iwff_ver_le,
                         peek_len > 0 ? peek[0] : 0, peek_len > 1 ? peek[1] : 0);
            }
            return 0;
        }

        // Posicionar no inicio do payload zlib (0x0C) e validar descompressao + T5 XFile
        if (fseek(fp, FASTFILE_IWFF_HEADER_SIZE, SEEK_SET) != 0) {
            fclose(fp);
            out_result->status = FF_ERR_IO;
            return 0;
        }

        uint8_t* comp_buf = (uint8_t*)malloc(payload_len);
        if (!comp_buf) {
            fclose(fp);
            out_result->status = FF_ERR_IO;
            return 0;
        }
        if (fread(comp_buf, 1, payload_len, fp) != payload_len) {
            free(comp_buf);
            fclose(fp);
            out_result->status = FF_ERR_IO;
            snprintf(out_result->message, sizeof(out_result->message), "Falha ao ler fluxo zlib IWff.");
            return 0;
        }
        fclose(fp);

        uint8_t* decomp_buf = nullptr;
        size_t decomp_len = 0;
        if (!BO1_ZlibDecompressAlloc(comp_buf, payload_len, MAX_IWFF_PAYLOAD, &decomp_buf, &decomp_len)) {
            free(comp_buf);
            out_result->status = FF_ERR_DECOMPRESS_FAIL;
            snprintf(out_result->message, sizeof(out_result->message),
                     "Falha ao descompactar stream zlib em %s v%u.",
                     out_result->magic_str, iwff_ver_le);
            return 0;
        }
        out_result->computed_crc32 = BO1_CRC32(comp_buf, payload_len);
        free(comp_buf);

        uint32_t xf_size = 0, str_cnt = 0, dep_cnt = 0, asset_cnt = 0;
        if (!ParseAndLoadT5ZoneBuffer(decomp_buf, decomp_len, 0,
                                      &xf_size, &str_cnt, &dep_cnt, &asset_cnt, nullptr)) {
            free(decomp_buf);
            out_result->status = FF_ERR_BOUNDS_OVERFLOW;
            snprintf(out_result->message, sizeof(out_result->message),
                     "Estrutura T5 XFile/XAssetList invalida apos descompressao de %s.",
                     out_result->magic_str);
            return 0;
        }
        free(decomp_buf);

        out_result->flags = FF_FLAG_ZLIB_COMPRESSED;
        out_result->is_compressed = 1;
        out_result->is_synthetic = 0;
        out_result->compressed_size = payload_len;
        out_result->uncompressed_size = (uint32_t)decomp_len;
        out_result->xfile_size = xf_size;
        out_result->script_string_count = str_cnt;
        out_result->depend_count = dep_cnt;
        out_result->asset_count = asset_cnt;
        out_result->status = FF_VALID_OK;
        snprintf(out_result->message, sizeof(out_result->message),
                 "Cabecalho valido (%s v%u, XFile=%u B, %u assets, ZLIB).",
                 out_result->magic_str, iwff_ver_le, xf_size, asset_cnt);
        return 1;
    }

    // ------------------------------------------------------------------------
    // Ramo 2: Container TAff Sintetico / Legado (24 bytes, v417) — Preservado
    // ------------------------------------------------------------------------
    if (file_size < (uint32_t)sizeof(FastFileHeader)) {
        fclose(fp);
        if (first_u32_le != FASTFILE_MAGIC && first_u32_le != FASTFILE_MAGIC_UNSIGNED) {
            out_result->magic = first_u32_le;
            out_result->status = FF_ERR_BAD_MAGIC;
            snprintf(out_result->message, sizeof(out_result->message),
                     "Magic invalido: 0x%08X (esperado IWff 0x%08X ou TAff 0x%08X)",
                     first_u32_le, FASTFILE_IWFF_PREFIX_LE, FASTFILE_MAGIC);
        } else {
            out_result->status = FF_ERR_IO;
            snprintf(out_result->message, sizeof(out_result->message),
                     "Arquivo menor que cabeçalho TAff (24 bytes).");
        }
        return 0;
    }

    rewind(fp);
    FastFileHeader header;
    if (fread(&header, sizeof(header), 1, fp) != 1) {
        fclose(fp);
        out_result->status = FF_ERR_IO;
        snprintf(out_result->message, sizeof(out_result->message), "Erro ao ler cabeçalho binario.");
        return 0;
    }

    out_result->magic = header.magic;
    out_result->version = header.version;
    out_result->flags = header.flags;
    out_result->asset_count = header.asset_count;
    out_result->compressed_size = header.compressed_size;
    out_result->uncompressed_size = header.uncompressed_size;
    out_result->is_synthetic = (header.flags & FF_FLAG_SYNTHETIC) ? 1 : 0;
    out_result->is_compressed = (header.flags & FF_FLAG_ZLIB_COMPRESSED) ? 1 : 0;

    if (header.magic != FASTFILE_MAGIC && header.magic != FASTFILE_MAGIC_UNSIGNED) {
        fclose(fp);
        out_result->status = FF_ERR_BAD_MAGIC;
        snprintf(out_result->message, sizeof(out_result->message),
                 "Magic invalido: 0x%08X (esperado IWff 0x%08X ou TAff 0x%08X)",
                 header.magic, FASTFILE_IWFF_PREFIX_LE, FASTFILE_MAGIC);
        return 0;
    }

    out_result->variant = FF_VARIANT_TAFF_SYNTHETIC;
    snprintf(out_result->magic_str, sizeof(out_result->magic_str),
             "%s", (header.magic == FASTFILE_MAGIC_UNSIGNED) ? "TAfu" : "TAff");

    if (header.version != FASTFILE_VERSION) {
        fclose(fp);
        out_result->status = FF_ERR_UNSUPPORTED_VERSION;
        snprintf(out_result->message, sizeof(out_result->message),
                 "Versao incompatível: %u (esperado %u)", header.version, FASTFILE_VERSION);
        return 0;
    }

    if (header.asset_count > MAX_FASTFILE_ASSETS ||
        header.uncompressed_size == 0 ||
        header.uncompressed_size > MAX_FASTFILE_PAYLOAD ||
        header.compressed_size > MAX_FASTFILE_PAYLOAD) {
        fclose(fp);
        out_result->status = FF_ERR_BOUNDS_OVERFLOW;
        snprintf(out_result->message, sizeof(out_result->message),
                 "Limites de payload/assets excedidos (assets=%u, comp=%u, uncomp=%u).",
                 header.asset_count, header.compressed_size, header.uncompressed_size);
        return 0;
    }

    uint32_t expected_min_size = (uint32_t)sizeof(FastFileHeader) + header.compressed_size +
                                 ((header.flags & FF_FLAG_HAS_CRC32) ? 4u : 0u);
    if (file_size < expected_min_size) {
        fclose(fp);
        out_result->status = FF_ERR_BOUNDS_OVERFLOW;
        snprintf(out_result->message, sizeof(out_result->message),
                 "Arquivo truncado (%u bytes < esperado %u bytes).", file_size, expected_min_size);
        return 0;
    }

    if (header.flags & FF_FLAG_HAS_CRC32) {
        uint8_t* buf = (uint8_t*)malloc(header.compressed_size);
        if (!buf) {
            fclose(fp);
            out_result->status = FF_ERR_IO;
            return 0;
        }
        if (fread(buf, header.compressed_size, 1, fp) != 1 ||
            fread(&out_result->expected_crc32, sizeof(uint32_t), 1, fp) != 1) {
            free(buf);
            fclose(fp);
            out_result->status = FF_ERR_IO;
            snprintf(out_result->message, sizeof(out_result->message), "Falha ao ler payload/CRC32.");
            return 0;
        }
        out_result->computed_crc32 = BO1_CRC32(buf, header.compressed_size);
        free(buf);

        if (out_result->computed_crc32 != out_result->expected_crc32) {
            fclose(fp);
            out_result->status = FF_ERR_CRC_MISMATCH;
            snprintf(out_result->message, sizeof(out_result->message),
                     "CRC32 divergente: calc=0x%08X esp=0x%08X",
                     out_result->computed_crc32, out_result->expected_crc32);
            return 0;
        }
    }

    fclose(fp);
    out_result->status = FF_VALID_OK;
    snprintf(out_result->message, sizeof(out_result->message),
             "Cabecalho valido (TAff v%u, %u assets, %s).",
             header.version, header.asset_count,
             out_result->is_compressed ? "ZLIB" : "RAW");
    return 1;
}

// ============================================================================
// Geradores de FastFiles Sintéticos (Comprimidos ou Raw + CRC32)
// ============================================================================

int DB_CreateSyntheticFastFileEx(const char* output_path, const char* zone_name,
                                 int enable_zlib, const uint8_t* custom_payload, uint32_t custom_len) {
    if (!output_path || !zone_name) return 0;

    uint8_t* raw_stream = nullptr;
    uint32_t raw_size = 0;
    uint32_t asset_count = 0;

    if (custom_payload && custom_len >= sizeof(uint32_t)) {
        // custom_payload inicia com uint32_t asset_count seguido dos registros [type, name[64], psize, data]
        memcpy(&asset_count, custom_payload, sizeof(uint32_t));
        raw_size = custom_len - (uint32_t)sizeof(uint32_t);
        raw_stream = (uint8_t*)malloc(raw_size);
        if (!raw_stream) return 0;
        memcpy(raw_stream, custom_payload + sizeof(uint32_t), raw_size);
    } else {
        const char* sample_assets[][3] = {
            { "rawfile", "scripts/sp/mod_init.gsc", "main() { level.zombie_round = 1; }" },
            { "material", "mc/mtl_zombie_prototype", "techset: custom_zombie; diffuse: mtl_zombie_col.tga" },
            { "image", "images/zombie_diffuse", "DXT5_TEXTURE_RAW_PAYLOAD_SIMULATED" },
            { "stringtable", "stringtables/zombie_perks.csv", "id,name,cost\n1,Juggernog,2500\n2,SpeedCola,3000\n3,QuickRevive,1500" }
        };
        asset_count = 4;

        for (uint32_t i = 0; i < asset_count; i++) {
            raw_size += (uint32_t)sizeof(uint32_t) + 64u + (uint32_t)sizeof(uint32_t) +
                        (uint32_t)strlen(sample_assets[i][2]) + 1u;
        }
        raw_stream = (uint8_t*)malloc(raw_size);
        if (!raw_stream) return 0;

        size_t off = 0;
        for (uint32_t i = 0; i < asset_count; i++) {
            uint32_t type = ASSET_TYPE_RAWFILE;
            if (strcmp(sample_assets[i][0], "material") == 0) type = ASSET_TYPE_MATERIAL;
            else if (strcmp(sample_assets[i][0], "image") == 0) type = ASSET_TYPE_IMAGE;
            else if (strcmp(sample_assets[i][0], "stringtable") == 0) type = ASSET_TYPE_STRINGTABLE;

            memcpy(raw_stream + off, &type, sizeof(uint32_t)); off += sizeof(uint32_t);
            char name_buf[64];
            memset(name_buf, 0, sizeof(name_buf));
            strncpy(name_buf, sample_assets[i][1], 63);
            memcpy(raw_stream + off, name_buf, 64); off += 64;

            uint32_t psize = (uint32_t)strlen(sample_assets[i][2]) + 1;
            memcpy(raw_stream + off, &psize, sizeof(uint32_t)); off += sizeof(uint32_t);
            memcpy(raw_stream + off, sample_assets[i][2], psize); off += psize;
        }
    }

    uint8_t* write_buf = raw_stream;
    uint32_t write_size = raw_size;
    uint32_t flags = FF_FLAG_SYNTHETIC | FF_FLAG_HAS_CRC32;
    uint8_t* comp_buf = nullptr;

    if (enable_zlib) {
        size_t comp_cap = raw_size + (raw_size / 4) + 128;
        comp_buf = (uint8_t*)malloc(comp_cap);
        size_t comp_len = 0;
        if (comp_buf && BO1_ZlibCompress(raw_stream, raw_size, comp_buf, comp_cap, &comp_len)) {
            write_buf = comp_buf;
            write_size = (uint32_t)comp_len;
            flags |= FF_FLAG_ZLIB_COMPRESSED;
        } else {
            free(comp_buf);
            comp_buf = nullptr;
        }
    }

    FILE* fp = fopen(output_path, "wb");
    if (!fp) {
        fprintf(stderr, "[BO1 FASTFILE] Erro ao criar arquivo FastFile sintetico em \"%s\"\n", output_path);
        free(comp_buf);
        free(raw_stream);
        return 0;
    }

    FastFileHeader header;
    header.magic = FASTFILE_MAGIC;
    header.version = FASTFILE_VERSION;
    header.flags = flags;
    header.asset_count = asset_count;
    header.compressed_size = write_size;
    header.uncompressed_size = raw_size;

    uint32_t crc = BO1_CRC32(write_buf, write_size);

    fwrite(&header, sizeof(header), 1, fp);
    fwrite(write_buf, write_size, 1, fp);
    fwrite(&crc, sizeof(uint32_t), 1, fp);
    fclose(fp);

    printf("[BO1 FASTFILE] FastFile Sintetico \"%s\" gerado (%u assets, raw=%u B, disk=%u B, %s, CRC=0x%08X).\n",
           output_path, asset_count, raw_size, write_size,
           (flags & FF_FLAG_ZLIB_COMPRESSED) ? "ZLIB" : "RAW", crc);

    free(comp_buf);
    free(raw_stream);
    return 1;
}

int DB_CreateSyntheticFastFile(const char* output_path, const char* zone_name) {
    return DB_CreateSyntheticFastFileEx(output_path, zone_name, 0, nullptr, 0);
}

int DB_CreateSyntheticIWffFastFile(const char* output_path, const char* zone_name,
                                   int signed_magic, uint32_t t5_version) {
    if (!output_path || !zone_name) return 0;
    if (t5_version == 0) t5_version = FASTFILE_IWFF_VER_T5_RETAIL;

    const char* script_strings[2] = { "zombie_round", "t5_synthetic_flag" };
    const char* depends[1] = { "common_zombie" };
    const char* rf1_name = "scripts/sp/t5_iwff_probe.gsc";
    const char* rf1_body = "main() { level.iwff_t5_synthetic = 1; }";
    const char* rf2_name = "stringtables/t5_iwff_info.csv";
    const char* rf2_body = "key,val\nvariant,IWff\n";

    uint32_t rf1_len = (uint32_t)strlen(rf1_body) + 1u;
    uint32_t rf2_len = (uint32_t)strlen(rf2_body) + 1u;

    uint8_t* raw = (uint8_t*)calloc(1, 8192u);
    if (!raw) return 0;

    size_t off = sizeof(T5XFileHeader);

    T5XAssetListHeader al;
    al.stringCount = 2;
    al.stringsPtr = 0xFFFFFFFFu;
    al.dependCount = 1;
    al.dependsPtr = 0xFFFFFFFFu;
    al.assetCount = 2;
    al.assetsPtr = 0xFFFFFFFFu;
    memcpy(raw + off, &al, sizeof(al));
    off += sizeof(al);

    uint32_t ptr_inline = 0xFFFFFFFFu;
    // Script strings
    for (int i = 0; i < 2; i++) { memcpy(raw + off, &ptr_inline, 4u); off += 4u; }
    for (int i = 0; i < 2; i++) {
        size_t sl = strlen(script_strings[i]) + 1u;
        memcpy(raw + off, script_strings[i], sl);
        off += sl;
    }

    // Depends
    memcpy(raw + off, &ptr_inline, 4u); off += 4u;
    {
        size_t dl = strlen(depends[0]) + 1u;
        memcpy(raw + off, depends[0], dl);
        off += dl;
    }

    // Asset table (2 inline T5 RAWFILE entries)
    uint32_t t5_rf_type = T5_ASSET_TYPE_RAWFILE;
    for (int i = 0; i < 2; i++) {
        memcpy(raw + off, &t5_rf_type, 4u); off += 4u;
        memcpy(raw + off, &ptr_inline, 4u); off += 4u;
    }

    // Inline RawFile 1 (plain inline bytes)
    int32_t zero_comp = 0;
    int32_t len1 = (int32_t)rf1_len;
    memcpy(raw + off, &ptr_inline, 4u); off += 4u;
    memcpy(raw + off, &zero_comp, 4u);  off += 4u;
    memcpy(raw + off, &len1, 4u);       off += 4u;
    memcpy(raw + off, &ptr_inline, 4u); off += 4u;
    memcpy(raw + off, rf1_name, strlen(rf1_name) + 1u); off += strlen(rf1_name) + 1u;
    memcpy(raw + off, rf1_body, rf1_len); off += rf1_len;

    // Inline RawFile 2 (plain inline bytes)
    int32_t len2 = (int32_t)rf2_len;
    memcpy(raw + off, &ptr_inline, 4u); off += 4u;
    memcpy(raw + off, &zero_comp, 4u);  off += 4u;
    memcpy(raw + off, &len2, 4u);       off += 4u;
    memcpy(raw + off, &ptr_inline, 4u); off += 4u;
    memcpy(raw + off, rf2_name, strlen(rf2_name) + 1u); off += strlen(rf2_name) + 1u;
    memcpy(raw + off, rf2_body, rf2_len); off += rf2_len;

    T5XFileHeader xf;
    memset(&xf, 0, sizeof(xf));
    xf.size = (uint32_t)(off - sizeof(T5XFileHeader));
    xf.externalSize = 0;
    xf.blockSize[5] = xf.size; // XFILE_BLOCK_VIRTUAL
    memcpy(raw, &xf, sizeof(xf));

    size_t comp_cap = off + (off / 4u) + 256u;
    uint8_t* comp_buf = (uint8_t*)malloc(comp_cap);
    size_t comp_len = 0;
    if (!comp_buf || !BO1_ZlibCompress(raw, off, comp_buf, comp_cap, &comp_len)) {
        free(comp_buf);
        free(raw);
        return 0;
    }

    FILE* fp = fopen(output_path, "wb");
    if (!fp) {
        free(comp_buf);
        free(raw);
        return 0;
    }

    IWffFileHeader hdr;
    memcpy(hdr.magic, signed_magic ? "IWff0100" : "IWffu100", 8u);
    hdr.version = t5_version;

    fwrite(&hdr, sizeof(hdr), 1, fp);
    fwrite(comp_buf, comp_len, 1, fp);
    fclose(fp);

    printf("[BO1 FASTFILE] IWff Sintetico (%s v%u) \"%s\" gerado (zone=%s, raw=%zu B, zlib=%zu B).\n",
           signed_magic ? "IWff0100" : "IWffu100", t5_version, output_path, zone_name, off, comp_len);

    free(comp_buf);
    free(raw);
    return 1;
}

// ============================================================================
// Carregamento de FastFile com Descompressão Zlib e Registro no Hunk
// ============================================================================

int DB_LoadFastFile(const char* filepath, FastFileStatus* out_status) {
    FastFileStatus local_status;
    memset(&local_status, 0, sizeof(local_status));
    if (out_status) {
        memset(out_status, 0, sizeof(FastFileStatus));
    }
    if (!filepath || !filepath[0]) {
        s_lastFastFileStatus = local_status;
        return 0;
    }

    FastFileValidationResult vres;
    if (!DB_ValidateFastFileHeader(filepath, &vres)) {
        local_status.validation_status = vres.status;
        local_status.variant = vres.variant;
        local_status.version = vres.version;
        strncpy(local_status.fastfile_name, filepath, 63);
        s_lastFastFileStatus = local_status;
        if (out_status) *out_status = local_status;
        if (vres.status == FF_ERR_NOT_FOUND) {
            printf("[BO1 FASTFILE] Arquivo FastFile \"%s\" nao encontrado no dispositivo (Aguardando arquivos do usuario).\n", filepath);
        } else {
            fprintf(stderr, "[BO1 FASTFILE] Rejeitado \"%s\": %s\n", filepath, vres.message);
        }
        return 0;
    }

    // Ramo IWff (Black Ops 1 PC: IWffu100 / IWff0100 com stream zlib)
    if (vres.variant == FF_VARIANT_IWFF_UNSIGNED || vres.variant == FF_VARIANT_IWFF_SIGNED) {
        FILE* fp = fopen(filepath, "rb");
        if (!fp) return 0;
        if (fseek(fp, FASTFILE_IWFF_HEADER_SIZE, SEEK_SET) != 0) {
            fclose(fp);
            return 0;
        }

        uint8_t* comp_buf = (uint8_t*)malloc(vres.compressed_size);
        if (!comp_buf || fread(comp_buf, 1, vres.compressed_size, fp) != vres.compressed_size) {
            free(comp_buf);
            fclose(fp);
            return 0;
        }
        fclose(fp);

        uint8_t* decomp_buf = nullptr;
        size_t decomp_len = 0;
        if (!BO1_ZlibDecompressAlloc(comp_buf, vres.compressed_size, MAX_IWFF_PAYLOAD, &decomp_buf, &decomp_len)) {
            free(comp_buf);
            if (out_status) out_status->validation_status = FF_ERR_DECOMPRESS_FAIL;
            return 0;
        }
        free(comp_buf);

        hunkUsed_t stats_before, stats_after;
        size_t total_mem = 0;
        Hunk_GetStats(&stats_before, &total_mem);

        uint32_t xf_size = 0, str_cnt = 0, dep_cnt = 0, zone_asset_cnt = 0, loaded_count = 0;
        int parsed = ParseAndLoadT5ZoneBuffer(decomp_buf, decomp_len, 1,
                                              &xf_size, &str_cnt, &dep_cnt, &zone_asset_cnt, &loaded_count);
        free(decomp_buf);

        if (!parsed) {
            if (out_status) out_status->validation_status = FF_ERR_BOUNDS_OVERFLOW;
            return 0;
        }

        Hunk_GetStats(&stats_after, &total_mem);

        local_status.loaded = (loaded_count > 0) ? 1 : 0;
        strncpy(local_status.fastfile_name, filepath, 63);
        local_status.asset_count = loaded_count;
        local_status.zone_asset_count = zone_asset_cnt;
        local_status.uncompressed_bytes = decomp_len;
        local_status.hunk_bytes_consumed = (size_t)(stats_after.permanent - stats_before.permanent);
        local_status.crc32 = vres.computed_crc32;
        local_status.was_compressed = 1;
        local_status.is_synthetic = 0;
        local_status.validation_status = (loaded_count > 0) ? FF_VALID_OK : FF_ERR_NO_SUPPORTED_ASSETS;
        local_status.variant = vres.variant;
        local_status.version = vres.version;
        local_status.script_string_count = str_cnt;
        local_status.depend_count = dep_cnt;
        s_lastFastFileStatus = local_status;
        if (out_status) *out_status = local_status;

        if (loaded_count == 0) {
            fprintf(stderr,
                    "[BO1 FASTFILE] %s v%u descompactado (%zu B, %u assets T5 declarados), mas 0 assets decodificaveis: nao considerado carregado.\n",
                    vres.magic_str, vres.version, decomp_len, zone_asset_cnt);
            return 0;
        }

        printf("[BO1 FASTFILE] %s v%u carregado: %u rawfiles registrados (%u assets T5 no XAssetList, %u strings, %zu bytes no Hunk).\n",
               vres.magic_str, vres.version, loaded_count, zone_asset_cnt, str_cnt,
               (size_t)(stats_after.permanent - stats_before.permanent));
        return 1;
    }

    // Ramo TAff (Sintetico / Legado v417) — Preservado integralmente
    FILE* fp = fopen(filepath, "rb");
    if (!fp) return 0;

    FastFileHeader header;
    if (fread(&header, sizeof(header), 1, fp) != 1) {
        fclose(fp);
        return 0;
    }

    uint8_t* disk_buf = (uint8_t*)malloc(header.compressed_size);
    if (!disk_buf) {
        fclose(fp);
        return 0;
    }
    if (fread(disk_buf, header.compressed_size, 1, fp) != 1) {
        free(disk_buf);
        fclose(fp);
        return 0;
    }
    fclose(fp);

    uint8_t* raw_stream = disk_buf;
    uint8_t* decomp_buf = nullptr;

    if (header.flags & FF_FLAG_ZLIB_COMPRESSED) {
        decomp_buf = (uint8_t*)malloc(header.uncompressed_size);
        size_t decomp_len = 0;
        if (!decomp_buf ||
            !BO1_ZlibDecompress(disk_buf, header.compressed_size, decomp_buf, header.uncompressed_size, &decomp_len) ||
            decomp_len != header.uncompressed_size) {
            fprintf(stderr, "[BO1 FASTFILE] Falha na descompressao zlib de \"%s\".\n", filepath);
            free(decomp_buf);
            free(disk_buf);
            if (out_status) out_status->validation_status = FF_ERR_DECOMPRESS_FAIL;
            return 0;
        }
        raw_stream = decomp_buf;
    }

    printf("[BO1 FASTFILE] Carregando FastFile: \"%s\" (Versao: %u, Assets: %u, Raw: %u B, %s)...\n",
           filepath, header.version, header.asset_count, header.uncompressed_size,
           (header.flags & FF_FLAG_ZLIB_COMPRESSED) ? "ZLIB" : "RAW");

    hunkUsed_t stats_before, stats_after;
    size_t total_mem = 0;
    Hunk_GetStats(&stats_before, &total_mem);

    uint32_t loaded_count = 0;
    size_t off = 0;
    for (uint32_t i = 0; i < header.asset_count; i++) {
        if (off + sizeof(uint32_t) + 64u + sizeof(uint32_t) > header.uncompressed_size) break;

        uint32_t type = 0;
        memcpy(&type, raw_stream + off, sizeof(uint32_t));
        off += sizeof(uint32_t);

        char name_buf[64];
        memcpy(name_buf, raw_stream + off, 64);
        name_buf[63] = '\0';
        off += 64;

        uint32_t psize = 0;
        memcpy(&psize, raw_stream + off, sizeof(uint32_t));
        off += sizeof(uint32_t);

        if (psize > header.uncompressed_size - off) break;

        if (DB_RegisterXAsset((XAssetType)type, name_buf, raw_stream + off, psize)) {
            loaded_count++;
        }
        off += psize;
    }

    free(decomp_buf);
    free(disk_buf);

    Hunk_GetStats(&stats_after, &total_mem);

    local_status.loaded = 1;
    strncpy(local_status.fastfile_name, filepath, 63);
    local_status.asset_count = loaded_count;
    local_status.zone_asset_count = header.asset_count;
    local_status.uncompressed_bytes = header.uncompressed_size;
    local_status.hunk_bytes_consumed = (size_t)(stats_after.permanent - stats_before.permanent);
    local_status.crc32 = vres.computed_crc32;
    local_status.was_compressed = vres.is_compressed;
    local_status.is_synthetic = vres.is_synthetic;
    local_status.validation_status = FF_VALID_OK;
    local_status.variant = FF_VARIANT_TAFF_SYNTHETIC;
    local_status.version = header.version;
    s_lastFastFileStatus = local_status;
    if (out_status) *out_status = local_status;

    printf("[BO1 FASTFILE] FastFile carregado com sucesso: %u assets integrados ao Hunk (%zu bytes).\n",
           loaded_count, (size_t)(stats_after.permanent - stats_before.permanent));
    return 1;
}

void DB_GetLastFastFileStatus(FastFileStatus* out_status) {
    if (!out_status) return;
    *out_status = s_lastFastFileStatus;
}

void DB_UnloadFastFile(const char* fastfile_name) {
    (void)fastfile_name;
    memset((void*)s_assetTable, 0, sizeof(s_assetTable));
    memset((void*)s_refTable, 0, sizeof(s_refTable));
    s_assetCount = 0;
    s_refCount = 0;
}

uint32_t DB_GetRefCount(void) {
    return s_refCount;
}

void DB_TruncateRefs(uint32_t saved_count) {
    if (saved_count < s_refCount) {
        for (uint32_t i = saved_count; i < s_refCount; i++) {
            memset((void*)&s_refTable[i], 0, sizeof(XAssetRefLink));
        }
        s_refCount = saved_count;
    }
}
