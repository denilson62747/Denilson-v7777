#include "bo1_types.h"
#include "bo1_entity.h"
#include "bo1_fastfile.h"
#include "bo1_asset_loaders.h"
#include "bo1_map_loader.h"

// Este arquivo valida a compilação pura e as garantias de tamanho do Mach-O arm64-apple-ios
// sem depender da glibc do Linux host

static_assert(sizeof(cplane_s) == 20, "cplane_s deve ter 20 bytes no Mach-O arm64");
static_assert(sizeof(float44) == 64, "float44 deve ter 64 bytes no Mach-O arm64");
static_assert(sizeof(hunkHeader_t) == 16, "hunkHeader_t deve ter 16 bytes no Mach-O arm64");
static_assert(sizeof(fileData_s) == 12, "fileData_s deve ter 12 bytes no Mach-O arm64");
static_assert(sizeof(AssetList) == 12, "AssetList deve ter 12 bytes no Mach-O arm64");
static_assert(sizeof(usercmd_s) == 44, "usercmd_s deve ter 44 bytes no Mach-O arm64");
static_assert(sizeof(playerState_s) == 84, "playerState_s deve ter 84 bytes no Mach-O arm64");
static_assert(sizeof(gclient_s) == 192, "gclient_s deve ter 192 bytes no Mach-O arm64");
static_assert(sizeof(gentity_s) == 136, "gentity_s deve ter 136 bytes no Mach-O arm64");
static_assert(offsetof(gentity_s, client) == 0x74, "offsetof(gentity_s, client) deve ser 0x74");
static_assert(offsetof(gentity_s, parent) == 0x78, "offsetof(gentity_s, parent) deve ser 0x78");

// Garantias Fase 8+: FastFile v2 (TAff + IWff), Assets, Materiais, XModels, ClipMap e GameWorld
static_assert(sizeof(FastFileHeader) == 24, "FastFileHeader = 24 bytes no Mach-O arm64");
static_assert(sizeof(IWffFileHeader) == 12, "IWffFileHeader = 12 bytes no Mach-O arm64");
static_assert(sizeof(T5XFileHeader) == 40, "T5XFileHeader = 40 bytes no Mach-O arm64");
static_assert(sizeof(T5XAssetListHeader) == 24, "T5XAssetListHeader = 24 bytes no Mach-O arm64");
static_assert(sizeof(XAssetEntry) == 16, "XAssetEntry = 16 bytes no Mach-O arm64");
static_assert(sizeof(XAssetRefLink) == 16, "XAssetRefLink = 16 bytes no Mach-O arm64");
static_assert(sizeof(BO1TextureBinaryHeader) == 20, "BO1TextureBinaryHeader = 20 bytes");
static_assert(sizeof(BO1TextureAsset) == 28, "BO1TextureAsset = 28 bytes");
static_assert(sizeof(BO1MaterialBinary) == 88, "BO1MaterialBinary = 88 bytes");
static_assert(sizeof(BO1MaterialAsset) == 32, "BO1MaterialAsset = 32 bytes");
static_assert(sizeof(BO1ModelBinaryHeader) == 100, "BO1ModelBinaryHeader = 100 bytes");
static_assert(sizeof(BO1ModelAsset) == 48, "BO1ModelAsset = 48 bytes");
static_assert(sizeof(BO1MapBrushBinary) == 96, "BO1MapBrushBinary = 96 bytes");
static_assert(sizeof(BO1MapWorldHeader) == 68, "BO1MapWorldHeader = 68 bytes");
static_assert(sizeof(BO1ClipMapHeader) == 12, "BO1ClipMapHeader = 12 bytes");
static_assert(sizeof(BO1LoadedBrush) == 160, "BO1LoadedBrush = 160 bytes");

// Garantias Fase 9: MAP_ENTS (Zonas, Portas, Spawners e Props)
static_assert(sizeof(BO1MapEntsHeader) == 20, "BO1MapEntsHeader = 20 bytes");
static_assert(sizeof(BO1MapZoneBinary) == 80, "BO1MapZoneBinary = 80 bytes");
static_assert(sizeof(BO1MapDoorBinary) == 136, "BO1MapDoorBinary = 136 bytes");
static_assert(sizeof(BO1MapSpawnerBinary) == 20, "BO1MapSpawnerBinary = 20 bytes");
static_assert(sizeof(BO1MapPropBinary) == 156, "BO1MapPropBinary = 156 bytes");

extern "C" int bo1_macho_abi_verify(void) {
    return (int)(sizeof(hunkHeader_t) + sizeof(gentity_s) + sizeof(BO1LoadedBrush) + sizeof(BO1MapPropBinary));
}
