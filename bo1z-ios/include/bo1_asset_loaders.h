#pragma once

#include "bo1_types.h"
#include "bo1_ptr32.h"
#include "bo1_fastfile.h"
#include "bo1_metal_pipeline.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Textures, Materials & 3D XModel Asset Loaders (Fase 8)
// Todos os ponteiros persistentes em Hunk utilizam ArenaPtr<T> (4 bytes)
// ============================================================================

#define TEX_MAGIC_RGBA8     0x38584554 // "TEX8"
#define MAT_MAGIC_V1        0x3154414D // "MAT1"
#define XMODEL_MAGIC_V1     0x31444D58 // "XMD1"

#define MAX_LOADED_TEXTURES 64
#define MAX_LOADED_MATS     64
#define MAX_LOADED_MODELS   64

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    TECH_LIT_COLOR = 0,
    TECH_LIT_TEXTURED = 1,
    TECH_EMISSIVE = 2,
    TECH_ZOMBIE_ORGANIC = 3
} BO1ShaderTechnique;

#pragma pack(push, 4)

struct BO1TextureBinaryHeader {
    uint32_t magic;            // "TEX8"
    uint32_t width;
    uint32_t height;
    uint32_t channels;         // 4 = RGBA8888
    uint32_t data_size;        // width * height * 4
};

struct BO1TextureAsset {
    uint32_t width;
    uint32_t height;
    uint32_t channels;
    uint32_t data_size;
    ArenaPtr<const char> name;
    ArenaPtr<uint8_t> rgba_pixels;
    int32_t gpu_slot;
};

struct BO1MaterialBinary {
    uint32_t magic;            // "MAT1"
    uint32_t technique;        // BO1ShaderTechnique
    uint32_t tint_rgba;
    float ambient_factor;
    float diffuse_factor;
    float specular_power;
    char texture_name[64];
};

struct BO1MaterialAsset {
    uint32_t technique;
    uint32_t tint_rgba;
    float ambient_factor;
    float diffuse_factor;
    float specular_power;
    int32_t texture_index;
    ArenaPtr<const char> name;
    ArenaPtr<const char> texture_name;
};

struct BO1ModelBinaryHeader {
    uint32_t magic;            // "XMD1"
    uint32_t vertex_count;
    uint32_t index_count;
    float mins[3];
    float maxs[3];
    char material_name[64];
};

struct BO1ModelAsset {
    uint32_t vertex_count;
    uint32_t index_count;
    float mins[3];
    float maxs[3];
    int32_t material_index;
    ArenaPtr<const char> name;
    ArenaPtr<MetalVertex3D> vertices;
    ArenaPtr<uint16_t> indices;
};

#pragma pack(pop)

static_assert(sizeof(BO1TextureBinaryHeader) == 20, "BO1TextureBinaryHeader = 20 bytes");
static_assert(sizeof(BO1TextureAsset) == 28, "BO1TextureAsset = 28 bytes");
static_assert(sizeof(BO1MaterialBinary) == 88, "BO1MaterialBinary = 88 bytes");
static_assert(sizeof(BO1MaterialAsset) == 32, "BO1MaterialAsset = 32 bytes");
static_assert(sizeof(BO1ModelBinaryHeader) == 100, "BO1ModelBinaryHeader = 100 bytes");
static_assert(sizeof(BO1ModelAsset) == 48, "BO1ModelAsset = 48 bytes");

void AssetLoaders_Init(void);
void AssetLoaders_Reset(void);
void AssetLoaders_Shutdown(void);

// Texturas RGBA8
int  Tex_LoadFromAsset(const char* asset_name);
const BO1TextureAsset* Tex_Find(const char* asset_name, int32_t* out_idx);
const BO1TextureAsset* Tex_GetByIndex(int32_t idx);
uint32_t Tex_GetCount(void);

// Materiais & Shaders
int  Mat_LoadFromAsset(const char* asset_name);
const BO1MaterialAsset* Mat_Find(const char* asset_name, int32_t* out_idx);
const BO1MaterialAsset* Mat_GetByIndex(int32_t idx);
uint32_t Mat_GetCount(void);

// Modelos 3D (XModel)
int  Model_LoadFromAsset(const char* asset_name);
BO1ModelAsset* Model_Find(const char* asset_name, int32_t* out_idx);
const BO1ModelAsset* Model_GetByIndex(int32_t idx);
uint32_t Model_GetCount(void);

// Builders binários para criação de payloads sintéticos independentes
size_t AssetBuild_ProceduralTextureRGBA8(uint32_t width, uint32_t height, uint32_t color_a, uint32_t color_b,
                                         uint8_t* out_buf, size_t max_len);
size_t AssetBuild_MaterialBlob(BO1ShaderTechnique tech, uint32_t tint_rgba, float spec,
                               const char* tex_name, uint8_t* out_buf, size_t max_len);
size_t AssetBuild_BoxModelBlob(const float mins[3], const float maxs[3], uint32_t rgba,
                               const char* mat_name, uint8_t* out_buf, size_t max_len);
size_t AssetBuild_HumanoidModelBlob(float scale, uint32_t torso_rgba, uint32_t head_rgba,
                                    const char* mat_name, uint8_t* out_buf, size_t max_len);

#ifdef __cplusplus
}
#endif
