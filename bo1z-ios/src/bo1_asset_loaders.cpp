#include "bo1_asset_loaders.h"
#include "bo1_memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static BO1TextureAsset* s_textures = nullptr;
static uint32_t s_texCount = 0;

static BO1MaterialAsset* s_materials = nullptr;
static uint32_t s_matCount = 0;

static BO1ModelAsset* s_models = nullptr;
static uint32_t s_modelCount = 0;

static int s_loadersInitialized = 0;

static const char* AllocHunkName(const char* src) {
    if (!src) return nullptr;
    size_t len = strlen(src) + 1;
    char* dst = (char*)Hunk_AllocLow((int)len, "AssetLoaderName");
    if (!dst) return nullptr;
    memcpy(dst, src, len);
    return dst;
}

void AssetLoaders_Init(void) {
    s_texCount = 0;
    s_matCount = 0;
    s_modelCount = 0;
    s_textures = (BO1TextureAsset*)Hunk_AllocLow((int)(sizeof(BO1TextureAsset) * MAX_LOADED_TEXTURES), "BO1Textures");
    s_materials = (BO1MaterialAsset*)Hunk_AllocLow((int)(sizeof(BO1MaterialAsset) * MAX_LOADED_MATS), "BO1Materials");
    s_models = (BO1ModelAsset*)Hunk_AllocLow((int)(sizeof(BO1ModelAsset) * MAX_LOADED_MODELS), "BO1Models");
    if (!s_textures || !s_materials || !s_models) {
        s_textures = nullptr;
        s_materials = nullptr;
        s_models = nullptr;
        s_loadersInitialized = 0;
        fprintf(stderr, "[BO1 LOADERS] Erro ao alocar tabelas de assets na Arena Hunk.\n");
        return;
    }
    memset((void*)s_textures, 0, sizeof(BO1TextureAsset) * MAX_LOADED_TEXTURES);
    memset((void*)s_materials, 0, sizeof(BO1MaterialAsset) * MAX_LOADED_MATS);
    memset((void*)s_models, 0, sizeof(BO1ModelAsset) * MAX_LOADED_MODELS);
    s_loadersInitialized = 1;
    printf("[BO1 LOADERS] Subsistemas de Texturas, Materiais e Modelos 3D inicializados (Hunk Arena).\n");
}

void AssetLoaders_Reset(void) {
    if (s_textures) memset((void*)s_textures, 0, sizeof(BO1TextureAsset) * MAX_LOADED_TEXTURES);
    if (s_materials) memset((void*)s_materials, 0, sizeof(BO1MaterialAsset) * MAX_LOADED_MATS);
    if (s_models) memset((void*)s_models, 0, sizeof(BO1ModelAsset) * MAX_LOADED_MODELS);
    s_texCount = 0;
    s_matCount = 0;
    s_modelCount = 0;
}

void AssetLoaders_Shutdown(void) {
    s_textures = nullptr;
    s_materials = nullptr;
    s_models = nullptr;
    s_texCount = 0;
    s_matCount = 0;
    s_modelCount = 0;
    s_loadersInitialized = 0;
}

// ============================================================================
// Texturas RGBA8
// ============================================================================

const BO1TextureAsset* Tex_Find(const char* asset_name, int32_t* out_idx) {
    if (!asset_name || !s_textures) return nullptr;
    for (uint32_t i = 0; i < s_texCount; i++) {
        if (s_textures[i].name != nullptr && strcmp(s_textures[i].name.get(), asset_name) == 0) {
            if (out_idx) *out_idx = (int32_t)i;
            return &s_textures[i];
        }
    }
    return nullptr;
}

const BO1TextureAsset* Tex_GetByIndex(int32_t idx) {
    if (!s_textures || idx < 0 || (uint32_t)idx >= s_texCount) return nullptr;
    return &s_textures[idx];
}

uint32_t Tex_GetCount(void) { return s_texCount; }

int Tex_LoadFromAsset(const char* asset_name) {
    if (!s_loadersInitialized || !asset_name) return -1;

    int32_t existing = -1;
    if (Tex_Find(asset_name, &existing)) return existing;
    if (s_texCount >= MAX_LOADED_TEXTURES) return -1;

    XAssetEntry entry;
    if (!DB_FindXAsset(ASSET_TYPE_IMAGE, asset_name, &entry) || entry.header == nullptr) {
        return -1;
    }
    if (entry.data_size < sizeof(BO1TextureBinaryHeader)) {
        return -1;
    }

    const uint8_t* raw = (const uint8_t*)entry.header.get();
    BO1TextureBinaryHeader hdr;
    memcpy(&hdr, raw, sizeof(hdr));

    if (hdr.magic != TEX_MAGIC_RGBA8 || hdr.channels != 4 ||
        hdr.width == 0 || hdr.width > 2048 || hdr.height == 0 || hdr.height > 2048) {
        return -1;
    }
    uint32_t expected_bytes = hdr.width * hdr.height * 4u;
    if (hdr.data_size != expected_bytes || entry.data_size < sizeof(hdr) + expected_bytes) {
        return -1;
    }

    uint8_t* pixels = (uint8_t*)Hunk_AllocLow((int)expected_bytes, "TexPixelsRGBA8");
    if (!pixels) return -1;
    memcpy(pixels, raw + sizeof(hdr), expected_bytes);

    int32_t idx = (int32_t)s_texCount;
    BO1TextureAsset* tex = &s_textures[s_texCount++];
    tex->width = hdr.width;
    tex->height = hdr.height;
    tex->channels = hdr.channels;
    tex->data_size = expected_bytes;
    tex->name = AllocHunkName(asset_name);
    tex->rgba_pixels = pixels;
    tex->gpu_slot = MetalRenderer_RegisterTexture(asset_name, hdr.width, hdr.height, pixels);
    return idx;
}

// ============================================================================
// Materiais & Shaders
// ============================================================================

const BO1MaterialAsset* Mat_Find(const char* asset_name, int32_t* out_idx) {
    if (!asset_name || !s_materials) return nullptr;
    for (uint32_t i = 0; i < s_matCount; i++) {
        if (s_materials[i].name != nullptr && strcmp(s_materials[i].name.get(), asset_name) == 0) {
            if (out_idx) *out_idx = (int32_t)i;
            return &s_materials[i];
        }
    }
    return nullptr;
}

const BO1MaterialAsset* Mat_GetByIndex(int32_t idx) {
    if (!s_materials || idx < 0 || (uint32_t)idx >= s_matCount) return nullptr;
    return &s_materials[idx];
}

uint32_t Mat_GetCount(void) { return s_matCount; }

int Mat_LoadFromAsset(const char* asset_name) {
    if (!s_loadersInitialized || !asset_name) return -1;

    int32_t existing = -1;
    if (Mat_Find(asset_name, &existing)) return existing;
    if (s_matCount >= MAX_LOADED_MATS) return -1;

    XAssetEntry entry;
    if (!DB_FindXAsset(ASSET_TYPE_MATERIAL, asset_name, &entry) || entry.header == nullptr) {
        return -1;
    }
    if (entry.data_size < sizeof(BO1MaterialBinary)) {
        return -1;
    }

    BO1MaterialBinary bin;
    memcpy(&bin, entry.header.get(), sizeof(bin));
    if (bin.magic != MAT_MAGIC_V1) return -1;
    bin.texture_name[63] = '\0';

    int32_t tex_idx = -1;
    if (bin.texture_name[0]) {
        DB_AddAssetRef(ASSET_TYPE_MATERIAL, asset_name, ASSET_TYPE_IMAGE, bin.texture_name);
        tex_idx = Tex_LoadFromAsset(bin.texture_name);
    }

    int32_t idx = (int32_t)s_matCount;
    BO1MaterialAsset* mat = &s_materials[s_matCount++];
    mat->technique = bin.technique;
    mat->tint_rgba = bin.tint_rgba;
    mat->ambient_factor = bin.ambient_factor;
    mat->diffuse_factor = bin.diffuse_factor;
    mat->specular_power = bin.specular_power;
    mat->texture_index = tex_idx;
    mat->name = AllocHunkName(asset_name);
    mat->texture_name = bin.texture_name[0] ? AllocHunkName(bin.texture_name) : nullptr;
    return idx;
}

// ============================================================================
// Modelos 3D (XModel)
// ============================================================================

BO1ModelAsset* Model_Find(const char* asset_name, int32_t* out_idx) {
    if (!asset_name || !s_models) return nullptr;
    for (uint32_t i = 0; i < s_modelCount; i++) {
        if (s_models[i].name != nullptr && strcmp(s_models[i].name.get(), asset_name) == 0) {
            if (out_idx) *out_idx = (int32_t)i;
            return &s_models[i];
        }
    }
    return nullptr;
}

const BO1ModelAsset* Model_GetByIndex(int32_t idx) {
    if (!s_models || idx < 0 || (uint32_t)idx >= s_modelCount) return nullptr;
    return &s_models[idx];
}

uint32_t Model_GetCount(void) { return s_modelCount; }

int Model_LoadFromAsset(const char* asset_name) {
    if (!s_loadersInitialized || !asset_name) return -1;

    int32_t existing = -1;
    if (Model_Find(asset_name, &existing)) return existing;
    if (s_modelCount >= MAX_LOADED_MODELS) return -1;

    XAssetEntry entry;
    if (!DB_FindXAsset(ASSET_TYPE_XMODEL, asset_name, &entry) || entry.header == nullptr) {
        return -1;
    }
    if (entry.data_size < sizeof(BO1ModelBinaryHeader)) return -1;

    const uint8_t* raw = (const uint8_t*)entry.header.get();
    BO1ModelBinaryHeader hdr;
    memcpy(&hdr, raw, sizeof(hdr));
    if (hdr.magic != XMODEL_MAGIC_V1 || hdr.vertex_count == 0 || hdr.index_count == 0 ||
        hdr.vertex_count > 4096 || hdr.index_count > 16384) {
        return -1;
    }
    hdr.material_name[63] = '\0';

    size_t verts_bytes = (size_t)hdr.vertex_count * sizeof(MetalVertex3D);
    size_t idxs_bytes = (size_t)hdr.index_count * sizeof(uint16_t);
    if (entry.data_size < sizeof(hdr) + verts_bytes + idxs_bytes) return -1;

    const MetalVertex3D* src_verts = (const MetalVertex3D*)(raw + sizeof(hdr));
    const uint16_t* src_idxs = (const uint16_t*)(raw + sizeof(hdr) + verts_bytes);
    for (uint32_t i = 0; i < hdr.index_count; i++) {
        if (src_idxs[i] >= hdr.vertex_count) return -1; // Índice fora dos limites!
    }

    MetalVertex3D* hunk_verts = (MetalVertex3D*)Hunk_AllocLow((int)verts_bytes, "XModelVerts");
    uint16_t* hunk_idxs = (uint16_t*)Hunk_AllocLow((int)idxs_bytes, "XModelIndices");
    if (!hunk_verts || !hunk_idxs) return -1;
    memcpy(hunk_verts, src_verts, verts_bytes);
    memcpy(hunk_idxs, src_idxs, idxs_bytes);

    int32_t mat_idx = -1;
    if (hdr.material_name[0]) {
        DB_AddAssetRef(ASSET_TYPE_XMODEL, asset_name, ASSET_TYPE_MATERIAL, hdr.material_name);
        mat_idx = Mat_LoadFromAsset(hdr.material_name);
    }

    int32_t idx = (int32_t)s_modelCount;
    BO1ModelAsset* mod = &s_models[s_modelCount++];
    mod->vertex_count = hdr.vertex_count;
    mod->index_count = hdr.index_count;
    memcpy(mod->mins, hdr.mins, sizeof(hdr.mins));
    memcpy(mod->maxs, hdr.maxs, sizeof(hdr.maxs));
    mod->material_index = mat_idx;
    mod->name = AllocHunkName(asset_name);
    mod->vertices = hunk_verts;
    mod->indices = hunk_idxs;
    return idx;
}

// ============================================================================
// Builders Sintéticos para Payloads de Teste
// ============================================================================

size_t AssetBuild_ProceduralTextureRGBA8(uint32_t width, uint32_t height, uint32_t color_a, uint32_t color_b,
                                         uint8_t* out_buf, size_t max_len) {
    size_t pixel_bytes = (size_t)width * (size_t)height * 4u;
    size_t total = sizeof(BO1TextureBinaryHeader) + pixel_bytes;
    if (!out_buf || max_len < total) return 0;

    BO1TextureBinaryHeader hdr;
    hdr.magic = TEX_MAGIC_RGBA8;
    hdr.width = width;
    hdr.height = height;
    hdr.channels = 4;
    hdr.data_size = (uint32_t)pixel_bytes;
    memcpy(out_buf, &hdr, sizeof(hdr));

    uint32_t* px = (uint32_t*)(out_buf + sizeof(hdr));
    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            uint32_t tile = (((x >> 2) + (y >> 2)) & 1u);
            px[y * width + x] = tile ? color_a : color_b;
        }
    }
    return total;
}

size_t AssetBuild_MaterialBlob(BO1ShaderTechnique tech, uint32_t tint_rgba, float spec,
                               const char* tex_name, uint8_t* out_buf, size_t max_len) {
    if (!out_buf || max_len < sizeof(BO1MaterialBinary)) return 0;
    BO1MaterialBinary bin;
    memset(&bin, 0, sizeof(bin));
    bin.magic = MAT_MAGIC_V1;
    bin.technique = (uint32_t)tech;
    bin.tint_rgba = tint_rgba;
    bin.ambient_factor = 0.25f;
    bin.diffuse_factor = 0.85f;
    bin.specular_power = spec;
    if (tex_name) strncpy(bin.texture_name, tex_name, 63);
    memcpy(out_buf, &bin, sizeof(bin));
    return sizeof(bin);
}

static void AppendBox(MetalVertex3D* verts, uint32_t* voff, uint16_t* idxs, uint32_t* ioff,
                      const float bmin[3], const float bmax[3], uint32_t rgba) {
    uint16_t base = (uint16_t)(*voff);
    MetalVertex3D box_v[8] = {
        { { bmin[0], bmin[1], bmin[2] }, { -0.57f, -0.57f, -0.57f }, { 0.0f, 0.0f }, rgba },
        { { bmax[0], bmin[1], bmin[2] }, {  0.57f, -0.57f, -0.57f }, { 1.0f, 0.0f }, rgba },
        { { bmax[0], bmax[1], bmin[2] }, {  0.57f,  0.57f, -0.57f }, { 1.0f, 1.0f }, rgba },
        { { bmin[0], bmax[1], bmin[2] }, { -0.57f,  0.57f, -0.57f }, { 0.0f, 1.0f }, rgba },
        { { bmin[0], bmin[1], bmax[2] }, { -0.57f, -0.57f,  0.57f }, { 0.0f, 0.0f }, rgba },
        { { bmax[0], bmin[1], bmax[2] }, {  0.57f, -0.57f,  0.57f }, { 1.0f, 0.0f }, rgba },
        { { bmax[0], bmax[1], bmax[2] }, {  0.57f,  0.57f,  0.57f }, { 1.0f, 1.0f }, rgba },
        { { bmin[0], bmax[1], bmax[2] }, { -0.57f,  0.57f,  0.57f }, { 0.0f, 1.0f }, rgba }
    };
    static const uint16_t box_i[36] = {
        0,1,2, 0,2,3, 4,6,5, 4,7,6, 0,4,5, 0,5,1,
        1,5,6, 1,6,2, 2,6,7, 2,7,3, 3,7,4, 3,4,0
    };
    memcpy(verts + (*voff), box_v, sizeof(box_v));
    for (int i = 0; i < 36; i++) idxs[(*ioff)++] = (uint16_t)(base + box_i[i]);
    *voff += 8;
}

size_t AssetBuild_BoxModelBlob(const float mins[3], const float maxs[3], uint32_t rgba,
                               const char* mat_name, uint8_t* out_buf, size_t max_len) {
    uint32_t vc = 8, ic = 36;
    size_t total = sizeof(BO1ModelBinaryHeader) + vc * sizeof(MetalVertex3D) + ic * sizeof(uint16_t);
    if (!out_buf || max_len < total) return 0;

    BO1ModelBinaryHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = XMODEL_MAGIC_V1;
    hdr.vertex_count = vc;
    hdr.index_count = ic;
    memcpy(hdr.mins, mins, 12);
    memcpy(hdr.maxs, maxs, 12);
    if (mat_name) strncpy(hdr.material_name, mat_name, 63);
    memcpy(out_buf, &hdr, sizeof(hdr));

    MetalVertex3D* verts = (MetalVertex3D*)(out_buf + sizeof(hdr));
    uint16_t* idxs = (uint16_t*)(out_buf + sizeof(hdr) + vc * sizeof(MetalVertex3D));
    uint32_t voff = 0, ioff = 0;
    AppendBox(verts, &voff, idxs, &ioff, mins, maxs, rgba);
    return total;
}

size_t AssetBuild_HumanoidModelBlob(float scale, uint32_t torso_rgba, uint32_t head_rgba,
                                    const char* mat_name, uint8_t* out_buf, size_t max_len) {
    // 3 volumes: pernas + tronco + cabeça = 24 vértices, 108 índices
    uint32_t vc = 24, ic = 108;
    size_t total = sizeof(BO1ModelBinaryHeader) + vc * sizeof(MetalVertex3D) + ic * sizeof(uint16_t);
    if (!out_buf || max_len < total) return 0;

    BO1ModelBinaryHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = XMODEL_MAGIC_V1;
    hdr.vertex_count = vc;
    hdr.index_count = ic;
    hdr.mins[0] = -14.0f * scale; hdr.mins[1] = -10.0f * scale; hdr.mins[2] = 0.0f;
    hdr.maxs[0] =  14.0f * scale; hdr.maxs[1] =  10.0f * scale; hdr.maxs[2] = 72.0f * scale;
    if (mat_name) strncpy(hdr.material_name, mat_name, 63);
    memcpy(out_buf, &hdr, sizeof(hdr));

    MetalVertex3D* verts = (MetalVertex3D*)(out_buf + sizeof(hdr));
    uint16_t* idxs = (uint16_t*)(out_buf + sizeof(hdr) + vc * sizeof(MetalVertex3D));
    uint32_t voff = 0, ioff = 0;

    float legs_min[3]  = { -9.0f * scale, -7.0f * scale,  0.0f * scale };
    float legs_max[3]  = {  9.0f * scale,  7.0f * scale, 30.0f * scale };
    float torso_min[3] = { -12.0f * scale, -8.0f * scale, 30.0f * scale };
    float torso_max[3] = {  12.0f * scale,  8.0f * scale, 54.0f * scale };
    float head_min[3]  = { -6.0f * scale, -6.0f * scale, 54.0f * scale };
    float head_max[3]  = {  6.0f * scale,  6.0f * scale, 70.0f * scale };

    AppendBox(verts, &voff, idxs, &ioff, legs_min, legs_max, torso_rgba);
    AppendBox(verts, &voff, idxs, &ioff, torso_min, torso_max, torso_rgba);
    AppendBox(verts, &voff, idxs, &ioff, head_min, head_max, head_rgba);
    return total;
}
