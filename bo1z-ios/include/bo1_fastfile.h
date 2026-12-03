#pragma once

#include "bo1_types.h"
#include "bo1_ptr32.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — FastFile (.ff) Loader, Validator & Asset Reference Graph
// Especificação baseada em formatos documentados/reconstruídos (Fase 8)
// ============================================================================

#define FASTFILE_MAGIC          0x54416666 // "TAff" (Treyarch FastFile sintetico/v417 legado)
#define FASTFILE_MAGIC_UNSIGNED 0x54416675 // "TAfu" (unsigned mod container legado)
#define FASTFILE_VERSION        0x01A1     // 417 (TAff sintetico)

// Assinaturas Black Ops 1 (T5) PC FastFile ("IWff0100" / "IWffu100")
// Ordem real dos bytes no arquivo: 'I','W','f','f' (0x49,0x57,0x66,0x66) => 0x66665749 em Little-Endian
#define FASTFILE_IWFF_PREFIX_LE       0x66665749u // "IWff" em uint32 little-endian
#define FASTFILE_IWFF_SUFFIX_SIGNED   0x30303130u // "0100" em uint32 little-endian ("IWff0100")
#define FASTFILE_IWFF_SUFFIX_UNSIGNED 0x30303175u // "u100" em uint32 little-endian ("IWffu100")
#define FASTFILE_IWFF_HEADER_SIZE     12u

// Versoes documentadas do FastFile / XFile para Call of Duty: Black Ops (T5) PC
#define FASTFILE_IWFF_VER_T5_RETAIL   473u        // 0x01D9 (BO1 PC/Console retail)
#define FASTFILE_IWFF_VER_T5_BETA     453u        // 0x01C5 (build T5 anterior)
#define FASTFILE_IWFF_VER_T5_ALT      454u        // 0x01C6 (build T5 adjacente)

#define T5_XFILE_BLOCK_COUNT          8u
#define T5_ASSET_TYPE_RAWFILE         0x24u       // 36 em Call of Duty: Black Ops (T5)

#define MAX_FASTFILE_ASSETS     4096
#define MAX_ASSET_REFS          2048
#define MAX_FASTFILE_PAYLOAD    (64u * 1024u * 1024u) // Limite seguro de 64 MB por zona TAff
#define MAX_IWFF_PAYLOAD        (128u * 1024u * 1024u) // Limite seguro de 128 MB por zona IWff

// Flags de FastFile
#define FF_FLAG_NONE            0u
#define FF_FLAG_SYNTHETIC       (1u << 0)
#define FF_FLAG_ZLIB_COMPRESSED (1u << 1)
#define FF_FLAG_HAS_CRC32       (1u << 2)

#ifdef __cplusplus
extern "C" {
#endif

// Variantes de container FastFile suportadas
typedef enum {
    FF_VARIANT_UNKNOWN        = 0,
    FF_VARIANT_TAFF_SYNTHETIC = 1, // "TAff" / "TAfu" v417 (cabecalho 24 bytes)
    FF_VARIANT_IWFF_UNSIGNED  = 2, // "IWffu100" (cabecalho 12 bytes + zlib + XFile T5)
    FF_VARIANT_IWFF_SIGNED    = 3  // "IWff0100" (cabecalho 12 bytes + zlib ou auth/Salsa20)
} FastFileVariant;

// Categorias de Assets do Motor (XAssetType)
typedef enum {
    ASSET_TYPE_PHYSPRESET = 0,
    ASSET_TYPE_PHYS_CONSTRAINTS = 1,
    ASSET_TYPE_DESTRUCTIBLEDEF = 2,
    ASSET_TYPE_XANIMPARTS = 3,
    ASSET_TYPE_XMODEL = 4,
    ASSET_TYPE_MATERIAL = 5,
    ASSET_TYPE_TECHNIQUE_SET = 6,
    ASSET_TYPE_IMAGE = 7,
    ASSET_TYPE_SOUND = 8,
    ASSET_TYPE_SOUND_PATCH = 9,
    ASSET_TYPE_CLIPMAP_SP = 10,
    ASSET_TYPE_CLIPMAP_MP = 11,
    ASSET_TYPE_GAMEWORLD_SP = 12,
    ASSET_TYPE_GAMEWORLD_MP = 13,
    ASSET_TYPE_MAP_ENTS = 14,
    ASSET_TYPE_RAWFILE = 15,
    ASSET_TYPE_STRINGTABLE = 16,
    ASSET_TYPE_COUNT = 17
} XAssetType;

typedef enum {
    FF_VALID_OK = 0,
    FF_ERR_NOT_FOUND = 1,
    FF_ERR_IO = 2,
    FF_ERR_BAD_MAGIC = 3,
    FF_ERR_UNSUPPORTED_VERSION = 4,
    FF_ERR_BOUNDS_OVERFLOW = 5,
    FF_ERR_CRC_MISMATCH = 6,
    FF_ERR_DECOMPRESS_FAIL = 7,
    FF_ERR_ENCRYPTED_OR_SIGNED = 8,
    FF_ERR_UNSUPPORTED_ENDIAN = 9,
    FF_ERR_NO_SUPPORTED_ASSETS = 10
} FFValidationStatus;

#pragma pack(push, 4)

// Cabeçalho binário do FastFile TAff legado/sintetico (24 bytes)
struct FastFileHeader {
    uint32_t magic;              // "TAff" (0x54416666)
    uint32_t version;            // 417 (0x01A1)
    uint32_t flags;              // Flags e propriedades (sintético, zlib, crc32)
    uint32_t asset_count;        // Quantidade de assets contidos
    uint32_t compressed_size;    // Tamanho do payload comprimido
    uint32_t uncompressed_size;  // Tamanho descompactado na memória
};

// Cabeçalho externo do FastFile Black Ops 1 PC (12 bytes)
struct IWffFileHeader {
    char     magic[8];           // "IWff0100" ou "IWffu100" (ordem ASCII real)
    uint32_t version;            // Little-Endian: 473 (0x1D9), 453 (0x1C5), 454 (0x1C6)
};

// Cabeçalho XFile interno após descompressão zlib do IWff T5 (40 bytes)
struct T5XFileHeader {
    uint32_t size;
    uint32_t externalSize;
    uint32_t blockSize[T5_XFILE_BLOCK_COUNT];
};

// Cabeçalho XAssetList T5 logo após T5XFileHeader (24 bytes)
struct T5XAssetListHeader {
    uint32_t stringCount;
    uint32_t stringsPtr;         // 0xFFFFFFFF quando stringCount > 0 (inline)
    uint32_t dependCount;
    uint32_t dependsPtr;         // 0xFFFFFFFF quando dependCount > 0 (inline)
    uint32_t assetCount;
    uint32_t assetsPtr;          // 0xFFFFFFFF quando assetCount > 0 (inline)
};

// Entrada de Asset no Registro Global (16 bytes em ARM64 via ArenaPtr)
struct XAssetEntry {
    uint32_t type;                     // XAssetType (4 bytes)
    ArenaPtr<const char> name;         // Nome do asset (4 bytes no ARM64 com ArenaPtr)
    ArenaPtr<void> header;             // Ponteiro para o payload no Hunk (4 bytes)
    uint32_t data_size;                // Tamanho em bytes dos dados (4 bytes)
};

// Link de referência cruzada entre assets armazenado na Arena Hunk (16 bytes)
struct XAssetRefLink {
    uint32_t parent_idx;               // Índice em s_assetTable (4 bytes)
    uint32_t child_type;               // XAssetType do destino (4 bytes)
    ArenaPtr<const char> child_name;   // Nome esperado do destino (4 bytes)
    int32_t resolved_idx;              // Índice resolvido ou -1 se ausente (4 bytes)
};

#pragma pack(pop)

static_assert(sizeof(FastFileHeader) == 24, "FastFileHeader deve ter exatamente 24 bytes");
static_assert(sizeof(IWffFileHeader) == 12, "IWffFileHeader deve ter exatamente 12 bytes");
static_assert(sizeof(T5XFileHeader) == 40, "T5XFileHeader deve ter exatamente 40 bytes");
static_assert(sizeof(T5XAssetListHeader) == 24, "T5XAssetListHeader deve ter exatamente 24 bytes");
static_assert(sizeof(XAssetEntry) == 16, "XAssetEntry deve ter exatamente 16 bytes");
static_assert(sizeof(XAssetRefLink) == 16, "XAssetRefLink deve ter exatamente 16 bytes");

typedef struct {
    FFValidationStatus status;
    uint32_t magic;
    uint32_t version;
    uint32_t flags;
    uint32_t asset_count;
    uint32_t compressed_size;
    uint32_t uncompressed_size;
    uint32_t file_size;
    uint32_t computed_crc32;
    uint32_t expected_crc32;
    int is_synthetic;
    int is_compressed;
    char message[128];
    FastFileVariant variant;
    char magic_str[12];
    uint32_t xfile_size;
    uint32_t script_string_count;
    uint32_t depend_count;
    int is_encrypted_or_signed;
} FastFileValidationResult;

typedef struct {
    int loaded;
    char fastfile_name[64];
    uint32_t asset_count;
    size_t uncompressed_bytes;
    size_t hunk_bytes_consumed;
    uint32_t crc32;
    int was_compressed;
    int is_synthetic;
    FFValidationStatus validation_status;
    FastFileVariant variant;
    uint32_t version;
    uint32_t zone_asset_count;
    uint32_t script_string_count;
    uint32_t depend_count;
} FastFileStatus;

typedef struct {
    XAssetType child_type;
    char child_name[64];
    int32_t resolved;
} XAssetRefInfo;

// API Principal do FastFile & Banco de Assets
void DB_Init(void);
void DB_Shutdown(void);
int  DB_ValidateFastFileHeader(const char* filepath, FastFileValidationResult* out_result);
int  DB_LoadFastFile(const char* filepath, FastFileStatus* out_status);
void DB_GetLastFastFileStatus(FastFileStatus* out_status);
void DB_UnloadFastFile(const char* fastfile_name);
int  DB_FindXAsset(XAssetType type, const char* name, XAssetEntry* out_entry);
int  DB_RegisterXAsset(XAssetType type, const char* name, const void* data, uint32_t data_size);
uint32_t DB_GetAssetCount(void);
const char* DB_AssetTypeName(XAssetType type);

// Sistema de Referências Cruzadas entre Assets (Fase 8)
int  DB_AddAssetRef(XAssetType parent_type, const char* parent_name,
                    XAssetType child_type, const char* child_name);
int  DB_ResolveDependencies(uint32_t* out_resolved, uint32_t* out_missing, uint32_t* out_cycles);
uint32_t DB_GetAssetRefs(XAssetType parent_type, const char* parent_name,
                         XAssetRefInfo* out_refs, uint32_t max_refs);
uint32_t DB_GetRefCount(void);
void     DB_TruncateRefs(uint32_t saved_count);

// Geradores de FastFiles Sintéticos Independentes (Zero violação de direitos autorais)
int  DB_CreateSyntheticFastFile(const char* output_path, const char* zone_name);
int  DB_CreateSyntheticFastFileEx(const char* output_path, const char* zone_name,
                                  int enable_zlib, const uint8_t* custom_payload, uint32_t custom_len);
int  DB_CreateSyntheticIWffFastFile(const char* output_path, const char* zone_name,
                                    int signed_magic, uint32_t t5_version);

#ifdef __cplusplus
}
#endif
