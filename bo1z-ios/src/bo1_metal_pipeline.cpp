#include "bo1_metal_pipeline.h"
#include "bo1_asset_loaders.h"
#include "bo1_map_loader.h"
#include "bo1_entity.h"
#include "bo1_player_weapons.h"
#include "bo1_audio_vfx.h"
#include "bo1_math.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MAX_STAGING_VERTICES 32768
#define MAX_STAGING_INDICES  65536
#define MAX_DRAW_BATCHES     512

static MetalRendererStats s_stats;
static MetalUniforms s_uniforms;
static MetalVertex3D s_stagingVerts[MAX_STAGING_VERTICES];
static uint16_t s_stagingIndices[MAX_STAGING_INDICES];
static uint32_t s_stagingVertCount = 0;
static uint32_t s_stagingIdxCount = 0;

static MetalDrawBatch s_batches[MAX_DRAW_BATCHES];
static uint32_t s_batchCount = 0;

static MetalTextureRecord s_texRecords[METAL_MAX_TEXTURES];
static uint32_t s_texRecordCount = 0;
static uint32_t s_textureGeneration = 1;

static const char* s_metalShadingLanguageSource =
    "#include <metal_stdlib>\n"
    "using namespace metal;\n"
    "\n"
    "struct VertexIn {\n"
    "    float3 position [[attribute(0)]];\n"
    "    float3 normal   [[attribute(1)]];\n"
    "    float2 uv       [[attribute(2)]];\n"
    "    uchar4 color    [[attribute(3)]];\n"
    "};\n"
    "\n"
    "struct VertexOut {\n"
    "    float4 position [[position]];\n"
    "    float3 normal;\n"
    "    float2 uv;\n"
    "    float4 color;\n"
    "};\n"
    "\n"
    "struct Uniforms {\n"
    "    float4x4 mvp;\n"
    "    float4x4 normalMatrix;\n"
    "    float4 lightDir;\n"
    "    float4 ambientColor;\n"
    "    float4 materialTint;\n"
    "    float specularPower;\n"
    "    float useTexture;\n"
    "    float2 pad;\n"
    "};\n"
    "\n"
    "vertex VertexOut bo1_vertex_main(VertexIn in [[stage_in]], constant Uniforms &uniforms [[buffer(1)]]) {\n"
    "    VertexOut out;\n"
    "    out.position = uniforms.mvp * float4(in.position, 1.0);\n"
    "    out.normal = (uniforms.normalMatrix * float4(in.normal, 0.0)).xyz;\n"
    "    out.uv = in.uv;\n"
    "    out.color = (float4(in.color) / 255.0) * uniforms.materialTint;\n"
    "    return out;\n"
    "}\n"
    "\n"
    "fragment float4 bo1_fragment_main(VertexOut in [[stage_in]], constant Uniforms &uniforms [[buffer(1)]]) {\n"
    "    float3 N = normalize(in.normal);\n"
    "    float3 L = normalize(uniforms.lightDir.xyz);\n"
    "    float diff = max(dot(N, L), 0.0);\n"
    "    float spec = pow(max(dot(N, normalize(L + float3(0.0, 0.0, 1.0))), 0.0), max(uniforms.specularPower, 4.0));\n"
    "    float3 light = uniforms.ambientColor.xyz + float3(diff * 0.8) + float3(spec * 0.15);\n"
    "    return in.color * float4(light, 1.0);\n"
    "}\n"
    "\n"
    "fragment float4 bo1_fragment_textured(VertexOut in [[stage_in]],\n"
    "                                      constant Uniforms &uniforms [[buffer(1)]],\n"
    "                                      texture2d<float> diffuseTex [[texture(0)]],\n"
    "                                      sampler texSampler [[sampler(0)]]) {\n"
    "    float4 texSample = (uniforms.useTexture > 0.5) ? diffuseTex.sample(texSampler, in.uv) : float4(1.0);\n"
    "    float3 N = normalize(in.normal);\n"
    "    float3 L = normalize(uniforms.lightDir.xyz);\n"
    "    float diff = max(dot(N, L), 0.0);\n"
    "    float3 light = uniforms.ambientColor.xyz + float3(diff * 0.85);\n"
    "    return in.color * texSample * float4(light, 1.0);\n"
    "}\n";

const char* MetalRenderer_GetMSLSource(void) {
    return s_metalShadingLanguageSource;
}

int MetalRenderer_Init(int width, int height) {
    memset(&s_stats, 0, sizeof(s_stats));
    memset(&s_uniforms, 0, sizeof(s_uniforms));
    memset(s_texRecords, 0, sizeof(s_texRecords));
    memset(s_batches, 0, sizeof(s_batches));
    s_stagingVertCount = 0;
    s_stagingIdxCount = 0;
    s_batchCount = 0;
    s_texRecordCount = 0;
    s_textureGeneration++;

    s_stats.initialized = 1;
    s_stats.viewport_width = width > 0 ? width : 1280;
    s_stats.viewport_height = height > 0 ? height : 720;
    s_stats.active_texture_slot = -1;
    s_stats.active_material_idx = -1;
    s_stats.texture_generation = s_textureGeneration;
    s_stats.active_backend = "Apple Metal 3 (A16 GPU Pipeline)";

    for (int i = 0; i < 4; i++) s_uniforms.modelViewProjection[i][i] = 1.0f;
    for (int i = 0; i < 4; i++) s_uniforms.normalMatrix[i][i] = 1.0f;

    s_uniforms.lightDirection[0] = 0.577f;
    s_uniforms.lightDirection[1] = 0.577f;
    s_uniforms.lightDirection[2] = 0.577f;

    s_uniforms.ambientColor[0] = 0.25f;
    s_uniforms.ambientColor[1] = 0.25f;
    s_uniforms.ambientColor[2] = 0.28f;

    s_uniforms.materialTint[0] = 1.0f;
    s_uniforms.materialTint[1] = 1.0f;
    s_uniforms.materialTint[2] = 1.0f;
    s_uniforms.materialTint[3] = 1.0f;
    s_uniforms.specularPower = 16.0f;

    printf("[BO1 METAL] Renderizador Metal 3 inicializado com sucesso (%dx%d).\n", width, height);
    printf("[BO1 METAL] Backend Ativo: %s\n", s_stats.active_backend);
    return 1;
}

void MetalRenderer_SetViewport(int width, int height) {
    if (width > 0) s_stats.viewport_width = width;
    if (height > 0) s_stats.viewport_height = height;
}

int32_t MetalRenderer_RegisterTexture(const char* name, uint32_t width, uint32_t height, const uint8_t* rgba_pixels) {
    if (!name || s_texRecordCount >= METAL_MAX_TEXTURES) return -1;
    for (uint32_t i = 0; i < s_texRecordCount; i++) {
        if (s_texRecords[i].active && strcmp(s_texRecords[i].name, name) == 0) {
            return (int32_t)i;
        }
    }
    int32_t slot = (int32_t)s_texRecordCount;
    MetalTextureRecord* rec = &s_texRecords[s_texRecordCount++];
    rec->active = 1;
    strncpy(rec->name, name, 63);
    rec->width = width;
    rec->height = height;
    rec->rgba_pixels = rgba_pixels;
    s_stats.textures_registered = s_texRecordCount;
    s_textureGeneration++;
    s_stats.texture_generation = s_textureGeneration;
    return slot;
}

void MetalRenderer_ClearTextures(void) {
    memset(s_texRecords, 0, sizeof(s_texRecords));
    s_texRecordCount = 0;
    s_stats.textures_registered = 0;
    s_stats.active_texture_slot = -1;
    s_stats.active_material_idx = -1;
    s_textureGeneration++;
    s_stats.texture_generation = s_textureGeneration;
}

uint32_t MetalRenderer_GetTextureGeneration(void) {
    return s_textureGeneration;
}

void MetalRenderer_BindMaterial(int32_t material_idx) {
    s_stats.active_material_idx = material_idx;
    const BO1MaterialAsset* mat = Mat_GetByIndex(material_idx);
    if (!mat) {
        s_stats.active_texture_slot = -1;
        s_uniforms.materialTint[0] = s_uniforms.materialTint[1] =
        s_uniforms.materialTint[2] = s_uniforms.materialTint[3] = 1.0f;
        s_uniforms.specularPower = 16.0f;
        s_uniforms.useTexture = 0.0f;
        return;
    }

    s_uniforms.materialTint[0] = ((mat->tint_rgba >> 0) & 0xFFu) / 255.0f;
    s_uniforms.materialTint[1] = ((mat->tint_rgba >> 8) & 0xFFu) / 255.0f;
    s_uniforms.materialTint[2] = ((mat->tint_rgba >> 16) & 0xFFu) / 255.0f;
    s_uniforms.materialTint[3] = ((mat->tint_rgba >> 24) & 0xFFu) / 255.0f;
    s_uniforms.specularPower = mat->specular_power > 1.0f ? mat->specular_power : 16.0f;

    const BO1TextureAsset* tex = Tex_GetByIndex(mat->texture_index);
    if (tex) {
        s_stats.active_texture_slot = tex->gpu_slot;
        s_uniforms.useTexture = 1.0f;
    } else {
        s_stats.active_texture_slot = -1;
        s_uniforms.useTexture = 0.0f;
    }
}

const MetalTextureRecord* MetalRenderer_GetTextureRecord(int32_t slot) {
    if (slot < 0 || (uint32_t)slot >= s_texRecordCount) return nullptr;
    return &s_texRecords[slot];
}

uint32_t MetalRenderer_GetTextureCount(void) {
    return s_texRecordCount;
}

void MetalRenderer_BeginFrame(void) {
    if (!s_stats.initialized) return;
    s_stats.total_draw_calls = 0;
    s_stats.batched_draw_calls = 0;
    s_stats.total_triangles = 0;
    s_stats.entities_submitted = 0;
    s_stats.map_brushes_submitted = 0;
    s_stats.models_submitted = 0;
    s_stagingVertCount = 0;
    s_stagingIdxCount = 0;
    s_batchCount = 0;
}

void MetalRenderer_DrawMesh(const MetalVertex3D* vertices, uint32_t vertex_count, const uint16_t* indices, uint32_t index_count) {
    if (!s_stats.initialized || !vertices || vertex_count == 0) return;

    s_stats.total_draw_calls++;
    if (indices && index_count > 0) {
        s_stats.total_triangles += (index_count / 3);
    } else {
        s_stats.total_triangles += (vertex_count / 3);
    }

    if (s_stagingVertCount + vertex_count <= MAX_STAGING_VERTICES &&
        (!indices || (s_stagingIdxCount + index_count <= MAX_STAGING_INDICES))) {
        uint16_t base_v = (uint16_t)s_stagingVertCount;
        uint32_t batch_idx_start = s_stagingIdxCount;
        memcpy(&s_stagingVerts[s_stagingVertCount], vertices, vertex_count * sizeof(MetalVertex3D));
        s_stagingVertCount += vertex_count;

        if (indices && index_count > 0) {
            for (uint32_t i = 0; i < index_count; i++) {
                s_stagingIndices[s_stagingIdxCount++] = (uint16_t)(base_v + indices[i]);
            }

            if (s_batchCount > 0) {
                MetalDrawBatch* prev = &s_batches[s_batchCount - 1];
                if (prev->material_idx == s_stats.active_material_idx &&
                    prev->texture_slot == s_stats.active_texture_slot &&
                    (prev->index_offset + prev->index_count) == batch_idx_start) {
                    prev->index_count += index_count;
                    return;
                }
            }
            if (s_batchCount < MAX_DRAW_BATCHES) {
                MetalDrawBatch* b = &s_batches[s_batchCount++];
                b->index_offset = batch_idx_start;
                b->index_count = index_count;
                b->material_idx = s_stats.active_material_idx;
                b->texture_slot = s_stats.active_texture_slot;
                memcpy(b->material_tint, s_uniforms.materialTint, sizeof(b->material_tint));
                b->specular_power = s_uniforms.specularPower;
                b->use_texture = s_uniforms.useTexture;
                s_stats.batched_draw_calls = s_batchCount;
            }
        }
    }
}

static uint32_t ColorForEntityType(uint32_t eType, uint32_t flags) {
    if (flags & ENT_FLAG_DOOR_OPEN) return 0x4444AA44;
    switch (eType) {
        case ET_ZOMBIE:        return 0xFF2244CC;
        case ET_DOOR_TRIGGER:  return 0xFF00AAFF;
        case ET_PERK_MACHINE:  return 0xFF22DD22;
        case ET_WEAPON_PICKUP: return 0xFFFFCC22;
        case ET_BARRICADE:     return 0xFF4477AA;
        case ET_SPAWNER:       return 0xFF8844AA;
        default:               return 0xFFAAAAAA;
    }
}

static void EmitBoxMesh(const float bmin[3], const float bmax[3], uint32_t rgba) {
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
    MetalRenderer_DrawMesh(box_v, 8, box_i, 36);
}

static void SubmitTransformedModel(const BO1ModelAsset* mod, const float origin[3], float yaw_deg) {
    if (!mod || mod->vertex_count == 0 || mod->vertex_count > 512 ||
        mod->vertices == nullptr || mod->indices == nullptr) {
        return;
    }

    MetalRenderer_BindMaterial(mod->material_index);

    MetalVertex3D xformed[512];
    float rad = yaw_deg * (M_PI / 180.0f);
    float c = cosf(rad), s = sinf(rad);
    const MetalVertex3D* src = mod->vertices.get();

    for (uint32_t i = 0; i < mod->vertex_count; i++) {
        xformed[i] = src[i];
        float lx = src[i].position[0];
        float ly = src[i].position[1];
        xformed[i].position[0] = origin[0] + (lx * c - ly * s);
        xformed[i].position[1] = origin[1] + (lx * s + ly * c);
        xformed[i].position[2] = origin[2] + src[i].position[2];

        float nx = src[i].normal[0];
        float ny = src[i].normal[1];
        xformed[i].normal[0] = nx * c - ny * s;
        xformed[i].normal[1] = nx * s + ny * c;
    }

    MetalRenderer_DrawMesh(xformed, mod->vertex_count, mod->indices.get(), mod->index_count);
    s_stats.models_submitted++;
}

uint32_t MetalRenderScene_SubmitWorld(void) {
    if (!s_stats.initialized) return 0;

    // 1. Submeter geometria do mapa carregado (CLIPMAP_SP / GAMEWORLD_SP) ou piso padrão
    BO1MapStatus mstat = MapLoader_GetStatus();
    if (mstat.loaded) {
        uint32_t bcount = 0;
        const BO1LoadedBrush* brushes = MapLoader_GetBrushes(&bcount);
        for (uint32_t i = 0; i < bcount; i++) {
            MetalRenderer_BindMaterial(brushes[i].material_index);
            EmitBoxMesh(brushes[i].mins, brushes[i].maxs, brushes[i].color_rgba);
            s_stats.map_brushes_submitted++;
        }
    } else {
        MetalRenderer_BindMaterial(-1);
        MetalVertex3D floor_v[4] = {
            { { -1600.0f, -1600.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f }, 0xFF282C34 },
            { {  1600.0f, -1600.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 0.0f }, 0xFF282C34 },
            { {  1600.0f,  1600.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f }, 0xFF282C34 },
            { { -1600.0f,  1600.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f }, 0xFF282C34 }
        };
        static const uint16_t floor_i[6] = { 0, 1, 2, 0, 2, 3 };
        MetalRenderer_DrawMesh(floor_v, 4, floor_i, 6);
    }

    // 2. Iterar entidades ativas: zumbis agrupados primeiro (batching de material unico) e demais entidades depois
    uint32_t submitted = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = MAX_CLIENTS; i < ENTITYNUM_WORLD; i++) {
            gentity_s* ent = G_GetEntity(i);
            if (!ent || !ent->inuse || (ent->flags & ENT_FLAG_DEAD)) continue;
            if (ent->eType == ET_PLAYER) continue;
            int is_zombie = (ent->eType == ET_ZOMBIE) ? 1 : 0;
            if ((pass == 0 && !is_zombie) || (pass == 1 && is_zombie)) continue;

            if (ent->model_asset != nullptr) {
                const BO1ModelAsset* mod = (const BO1ModelAsset*)ent->model_asset.get();
                SubmitTransformedModel(mod, ent->origin, ent->angles[1]);
            } else {
                MetalRenderer_BindMaterial(-1);
                float bmin[3] = {
                    ent->origin[0] + ent->mins[0],
                    ent->origin[1] + ent->mins[1],
                    ent->origin[2] + ent->mins[2]
                };
                float bmax[3] = {
                    ent->origin[0] + ent->maxs[0],
                    ent->origin[1] + ent->maxs[1],
                    ent->origin[2] + ent->maxs[2]
                };
                uint32_t rgba = ColorForEntityType(ent->eType, ent->flags);
                EmitBoxMesh(bmin, bmax, rgba);
            }
            submitted++;
        }
    }

    // 3. Partículas VFX ativas (muzzle flash, faíscas, sangue, poeira)
    uint32_t max_vfx = 0;
    const BO1VFXParticle* particles = AudioVFX_GetParticles(&max_vfx);
    if (particles) {
        MetalRenderer_BindMaterial(-1);
        for (uint32_t i = 0; i < max_vfx; i++) {
            if (!particles[i].active) continue;
            float sz = particles[i].size > 0.2f ? particles[i].size : 1.0f;
            float bmin[3] = {
                particles[i].pos[0] - sz,
                particles[i].pos[1] - sz,
                particles[i].pos[2] - sz
            };
            float bmax[3] = {
                particles[i].pos[0] + sz,
                particles[i].pos[1] + sz,
                particles[i].pos[2] + sz
            };
            EmitBoxMesh(bmin, bmax, particles[i].color_rgba);
        }
    }

    // 4. Viewmodel 3D da arma em primeira pessoa (apenas se XModel estiver carregado no FastFile)
    const BO1ModelAsset* viewmodel = Model_Find("xmodel/weapon_viewmodel_synth", nullptr);
    gentity_s* player = PW_GetPlayerEntity();
    if (viewmodel && player && !(player->flags & ENT_FLAG_DEAD)) {
        BO1AudioVFXStatus avx = AudioVFX_GetStatus();
        float yaw = player->angles[1] * (M_PI / 180.0f);
        float pitch = player->angles[0] * (M_PI / 180.0f);
        float cp = cosf(pitch), sp = sinf(pitch);
        float fx = cosf(yaw) * cp, fy = sinf(yaw) * cp, fz = -sp;
        float rx = sinf(yaw), ry = -cosf(yaw);
        float ux = cosf(yaw) * sp, uy = sinf(yaw) * sp, uz = cp;

        float fwd_dist = 18.0f - avx.weapon_recoil_kick * 4.5f;
        float right_off = 6.5f + avx.weapon_bob_x * 1.2f;
        float up_off = -5.5f + avx.weapon_bob_y * 1.2f;
        float vm_origin[3] = {
            player->origin[0] + fx * fwd_dist + rx * right_off + ux * up_off,
            player->origin[1] + fy * fwd_dist + ry * right_off + uy * up_off,
            (player->origin[2] + 56.0f) + fz * fwd_dist + uz * up_off
        };
        SubmitTransformedModel(viewmodel, vm_origin, player->angles[1]);
    }

    s_stats.entities_submitted = submitted;
    return submitted;
}

void MetalRenderer_BuildUniformsForPlayer(MetalUniforms* out_uniforms) {
    if (!out_uniforms) return;
    memset(out_uniforms, 0, sizeof(MetalUniforms));

    float aspect = (s_stats.viewport_height > 0)
                       ? ((float)s_stats.viewport_width / (float)s_stats.viewport_height)
                       : 1.77f;
    float fov_rad = 65.0f * (M_PI / 180.0f);
    float f = 1.0f / tanf(fov_rad * 0.5f);
    float znear = 1.0f, zfar = 4096.0f;

    float proj[4][4];
    memset(proj, 0, sizeof(proj));
    proj[0][0] = f / aspect;
    proj[1][1] = f;
    proj[2][2] = zfar / (zfar - znear);
    proj[2][3] = 1.0f;
    proj[3][2] = (-znear * zfar) / (zfar - znear);

    gentity_s* player = PW_GetPlayerEntity();
    float px = player ? player->origin[0] : 0.0f;
    float py = player ? player->origin[1] : 0.0f;
    float pz = player ? (player->origin[2] + 56.0f) : 56.0f;
    float yaw = player ? (player->angles[1] * (M_PI / 180.0f)) : 0.0f;
    float pitch = player ? (player->angles[0] * (M_PI / 180.0f)) : 0.0f;
    float cp = cosf(pitch), sp = sinf(pitch);

    float fx = cosf(yaw) * cp, fy = sinf(yaw) * cp, fz = -sp;
    float rx = sinf(yaw), ry = -cosf(yaw), rz = 0.0f;
    float ux = cosf(yaw) * sp, uy = sinf(yaw) * sp, uz = cp;

    float view[4][4];
    memset(view, 0, sizeof(view));
    view[0][0] = rx; view[0][1] = ux; view[0][2] = fx;
    view[1][0] = ry; view[1][1] = uy; view[1][2] = fy;
    view[2][0] = rz; view[2][1] = uz; view[2][2] = fz;
    view[3][0] = -(rx * px + ry * py + rz * pz);
    view[3][1] = -(ux * px + uy * py + uz * pz);
    view[3][2] = -(fx * px + fy * py + fz * pz);
    view[3][3] = 1.0f;

    MatrixMultiply4x4(view, proj, out_uniforms->modelViewProjection);
    for (int i = 0; i < 4; i++) out_uniforms->normalMatrix[i][i] = 1.0f;
    out_uniforms->lightDirection[0] = s_uniforms.lightDirection[0];
    out_uniforms->lightDirection[1] = s_uniforms.lightDirection[1];
    out_uniforms->lightDirection[2] = s_uniforms.lightDirection[2];

    BO1AudioVFXStatus avx = AudioVFX_GetStatus();
    float muzzle_boost = avx.muzzle_flash_intensity * 0.45f;
    out_uniforms->ambientColor[0] = s_uniforms.ambientColor[0] + muzzle_boost;
    out_uniforms->ambientColor[1] = s_uniforms.ambientColor[1] + muzzle_boost * 0.75f;
    out_uniforms->ambientColor[2] = s_uniforms.ambientColor[2] + muzzle_boost * 0.25f;
    memcpy(out_uniforms->materialTint, s_uniforms.materialTint, sizeof(s_uniforms.materialTint));
    out_uniforms->specularPower = s_uniforms.specularPower;
    out_uniforms->useTexture = s_uniforms.useTexture;
}

void MetalRenderer_BuildUniformsForBatch(const MetalUniforms* base_uniforms,
                                         const MetalDrawBatch* batch,
                                         MetalUniforms* out_uniforms) {
    if (!base_uniforms || !batch || !out_uniforms) return;
    *out_uniforms = *base_uniforms;
    memcpy(out_uniforms->materialTint, batch->material_tint, sizeof(out_uniforms->materialTint));
    out_uniforms->specularPower = batch->specular_power;
    out_uniforms->useTexture = batch->use_texture;
}

const MetalVertex3D* MetalRenderer_GetStagingVertices(uint32_t* out_count) {
    if (out_count) *out_count = s_stagingVertCount;
    return s_stagingVerts;
}

const uint16_t* MetalRenderer_GetStagingIndices(uint32_t* out_count) {
    if (out_count) *out_count = s_stagingIdxCount;
    return s_stagingIndices;
}

const MetalDrawBatch* MetalRenderer_GetDrawBatches(uint32_t* out_count) {
    if (out_count) *out_count = s_batchCount;
    return s_batches;
}

void MetalRenderer_EndFrame(float delta_time) {
    if (!s_stats.initialized) return;

    if (delta_time > 0.0001f) {
        s_stats.frame_time_ms = delta_time * 1000.0f;
        s_stats.current_fps = 1.0f / delta_time;
    } else {
        s_stats.current_fps = 60.0f;
        s_stats.frame_time_ms = 16.6f;
    }
}

void MetalRenderer_Shutdown(void) {
    if (s_stats.initialized) {
        printf("[BO1 METAL] Finalizando Renderizador Metal.\n");
        s_stats.initialized = 0;
        s_stagingVertCount = 0;
        s_stagingIdxCount = 0;
        s_batchCount = 0;
        s_texRecordCount = 0;
        s_textureGeneration++;
    }
}

MetalRendererStats MetalRenderer_GetStats(void) {
    return s_stats;
}
