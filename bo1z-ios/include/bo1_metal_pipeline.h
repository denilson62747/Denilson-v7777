#pragma once

#include "bo1_types.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Native Metal 3 Graphics Pipeline Interface (Fase 8)
// Suporte a Texturas RGBA8, Materiais, Shaders MSL texturizados e XModels
// ============================================================================

#define METAL_MAX_TEXTURES 64

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float position[3];  // x, y, z (12 bytes)
    float normal[3];    // nx, ny, nz (12 bytes)
    float uv[2];        // u, v (8 bytes)
    uint32_t color;     // RGBA (4 bytes)
} MetalVertex3D;

typedef struct {
    float modelViewProjection[4][4];
    float normalMatrix[4][4];
    float lightDirection[4];
    float ambientColor[4];
    float materialTint[4];
    float specularPower;
    float useTexture;
    float pad[2];
} MetalUniforms;

typedef struct {
    int active;
    char name[64];
    uint32_t width;
    uint32_t height;
    const uint8_t* rgba_pixels;
} MetalTextureRecord;

typedef struct {
    uint32_t index_offset;
    uint32_t index_count;
    int32_t  material_idx;
    int32_t  texture_slot;
    float    material_tint[4];
    float    specular_power;
    float    use_texture;
} MetalDrawBatch;

typedef struct {
    int initialized;
    int viewport_width;
    int viewport_height;
    uint32_t total_draw_calls;
    uint32_t batched_draw_calls;
    uint32_t total_triangles;
    uint32_t entities_submitted;
    uint32_t map_brushes_submitted;
    uint32_t models_submitted;
    uint32_t textures_registered;
    uint32_t texture_generation;
    int32_t active_texture_slot;
    int32_t active_material_idx;
    float current_fps;
    float frame_time_ms;
    const char* active_backend;
} MetalRendererStats;

// Ciclo de vida do Renderizador Metal
int  MetalRenderer_Init(int width, int height);
void MetalRenderer_SetViewport(int width, int height);
void MetalRenderer_BeginFrame(void);
void MetalRenderer_DrawMesh(const MetalVertex3D* vertices, uint32_t vertex_count, const uint16_t* indices, uint32_t index_count);
void MetalRenderer_EndFrame(float delta_time);
void MetalRenderer_Shutdown(void);
MetalRendererStats MetalRenderer_GetStats(void);

// Fase 8/10: Texturas, Materiais & Reconstrução de Recursos Metal
int32_t MetalRenderer_RegisterTexture(const char* name, uint32_t width, uint32_t height, const uint8_t* rgba_pixels);
void    MetalRenderer_ClearTextures(void);
uint32_t MetalRenderer_GetTextureGeneration(void);
void    MetalRenderer_BindMaterial(int32_t material_idx);
const MetalTextureRecord* MetalRenderer_GetTextureRecord(int32_t slot);
uint32_t MetalRenderer_GetTextureCount(void);

// Submissão de cena (Map Brushes + XModels de Entidades + Batches + Câmera)
uint32_t MetalRenderScene_SubmitWorld(void);
void     MetalRenderer_BuildUniformsForPlayer(MetalUniforms* out_uniforms);
void     MetalRenderer_BuildUniformsForBatch(const MetalUniforms* base_uniforms,
                                             const MetalDrawBatch* batch,
                                             MetalUniforms* out_uniforms);
const MetalVertex3D* MetalRenderer_GetStagingVertices(uint32_t* out_count);
const uint16_t*      MetalRenderer_GetStagingIndices(uint32_t* out_count);
const MetalDrawBatch* MetalRenderer_GetDrawBatches(uint32_t* out_count);

// Código MSL oficial embutido para compilação no pipeline do iOS
const char* MetalRenderer_GetMSLSource(void);

#ifdef __cplusplus
}
#endif
