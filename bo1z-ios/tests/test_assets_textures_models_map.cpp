#include "bo1_memory.h"
#include "bo1_fastfile.h"
#include "bo1_asset_loaders.h"
#include "bo1_map_loader.h"
#include "bo1_metal_pipeline.h"
#include "bo1_entity.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    printf("=== TESTE FASE 8: TEXTURAS RGBA8, MATERIAIS, XMODELS, MAPA E COLISOES ===\n");

    assert(Hunk_Init(64 * 1024 * 1024) == 1);
    DB_Init();
    AssetLoaders_Init();
    MapLoader_Init();
    assert(G_InitEntities() == 1);
    assert(MetalRenderer_Init(1280, 720) == 1);

    const char* map_ff = "/tmp/bo1_p8_map_test.ff";
    assert(DB_CreateSyntheticMapFastFile(map_ff, "bunker_v8", 1) == 1);

    FastFileStatus fstat;
    assert(DB_LoadFastFile(map_ff, &fstat) == 1);
    assert(fstat.loaded == 1 && fstat.was_compressed == 1);

    // 1. Carregar XModels (cascateando Material e Textura RGBA8 para Metal 3)
    assert(Model_LoadFromAsset("xmodel/zombie_walker_synth") >= 0);
    assert(Model_LoadFromAsset("xmodel/supply_crate_synth") >= 0);
    assert(Model_LoadFromAsset("xmodel/perk_machine_synth") >= 0);
    assert(Model_GetCount() == 3);

    int32_t zidx = -1;
    BO1ModelAsset* zmod = Model_Find("xmodel/zombie_walker_synth", &zidx);
    assert(zmod != nullptr && zidx >= 0);
    assert(zmod->vertex_count == 24 && zmod->index_count == 108);
    assert(zmod->material_index >= 0);

    const BO1MaterialAsset* zmat = Mat_GetByIndex(zmod->material_index);
    assert(zmat != nullptr && zmat->technique == TECH_ZOMBIE_ORGANIC);
    assert(zmat->texture_index >= 0);

    const BO1TextureAsset* ztex = Tex_GetByIndex(zmat->texture_index);
    assert(ztex != nullptr && ztex->width == 16 && ztex->height == 16 && ztex->channels == 4);
    assert(ztex->gpu_slot >= 0);
    printf("  [OK] XModels (%u), Materiais e Texturas RGBA8 carregados com ArenaPtr<T>.\n", Model_GetCount());

    // 2. Testar proteção contra XModel corrompido com índice fora dos limites
    BO1ModelBinaryHeader bad_mod;
    memset(&bad_mod, 0, sizeof(bad_mod));
    bad_mod.magic = XMODEL_MAGIC_V1;
    bad_mod.vertex_count = 4;
    bad_mod.index_count = 3;
    uint8_t bad_blob[sizeof(BO1ModelBinaryHeader) + 4 * sizeof(MetalVertex3D) + 3 * sizeof(uint16_t)];
    memset(bad_blob, 0, sizeof(bad_blob));
    memcpy(bad_blob, &bad_mod, sizeof(bad_mod));
    uint16_t bad_idx[3] = { 0, 1, 99 }; // 99 >= vertex_count(4)
    memcpy(bad_blob + sizeof(bad_mod) + 4 * sizeof(MetalVertex3D), bad_idx, sizeof(bad_idx));
    assert(DB_RegisterXAsset(ASSET_TYPE_XMODEL, "xmodel/corrupt_test", bad_blob, sizeof(bad_blob)) == 1);
    assert(Model_LoadFromAsset("xmodel/corrupt_test") < 0);
    printf("  [OK] Loader XModel rejeitou indice fora de bounds.\n");

    // 3. Carregar Map + ClipMap (cplane_s)
    assert(MapLoader_LoadFromDB("bunker_v8") == 1);
    BO1MapStatus mstat = MapLoader_GetStatus();
    assert(mstat.loaded == 1 && mstat.brush_count == 6 && mstat.plane_count == 36);

    uint32_t bcount = 0;
    const BO1LoadedBrush* brushes = MapLoader_GetBrushes(&bcount);
    assert(brushes != nullptr && bcount == 6);
    assert(fabsf(brushes[5].planes[0].normal[0] - 1.0f) < 1e-4f);

    // Verificar grafo de referências cruzadas de assets
    uint32_t ref_res = 0, ref_miss = 0, ref_cyc = 0;
    assert(DB_ResolveDependencies(&ref_res, &ref_miss, &ref_cyc) == 1);
    assert(ref_res >= 6 && ref_miss == 0 && ref_cyc == 0);
    printf("  [OK] MapLoader carregou %u brushes e %u cplane_s; grafo sem falhas (%u refs).\n",
           mstat.brush_count, mstat.plane_count, ref_res);

    // 4. Testar TraceRay e Colisão AABB no pilar central (X: 120..180, Y: 120..180)
    float start[3] = { 0.0f, 150.0f, 40.0f };
    float dir[3] = { 1.0f, 0.0f, 0.0f };
    BO1TraceResult tr;
    assert(CM_TraceRay(start, dir, 500.0f, &tr) == 1);
    assert(tr.entity_num == ENTITYNUM_WORLD);
    assert(fabsf(tr.hit_pos[0] - 120.0f) < 0.5f);

    float ppos[3] = { 108.0f, 150.0f, 0.0f };
    float pvel[3] = { 240.0f, 0.0f, 0.0f };
    CM_ResolvePlayerMovement(ppos, 16.0f, 72.0f, pvel, 0.1f);
    assert(ppos[0] <= 120.0f - 16.0f + 0.05f);
    printf("  [OK] Colisoes cplane_s/AABB (CM_TraceRay e CM_ResolvePlayerMovement) validadas.\n");

    // 5. Submissão Metal 3 (Map Brushes + Entidade com XModel)
    gentity_s* ent = G_Spawn(ET_ZOMBIE, "actor_zombie_walker", "zombie_test");
    assert(ent != nullptr);
    ent->origin[0] = 300.0f;
    ent->origin[1] = 150.0f;
    ent->model_asset = zmod;

    MetalRenderer_BeginFrame();
    uint32_t ents = MetalRenderScene_SubmitWorld();
    MetalRendererStats rstats = MetalRenderer_GetStats();
    assert(ents == 1);
    assert(rstats.map_brushes_submitted == 6);
    assert(rstats.models_submitted == 1);
    assert(rstats.textures_registered >= 3);
    assert(rstats.total_draw_calls == 7);

    uint32_t vc = 0, ic = 0;
    const MetalVertex3D* verts = MetalRenderer_GetStagingVertices(&vc);
    const uint16_t* inds = MetalRenderer_GetStagingIndices(&ic);
    assert(verts != nullptr && inds != nullptr && vc > 48 && ic > 200);
    printf("  [OK] Pipeline Metal 3 submeteu %u brushes e %u XModel (%u vertices, %u indices).\n",
           rstats.map_brushes_submitted, rstats.models_submitted, vc, ic);

    remove(map_ff);
    MetalRenderer_Shutdown();
    G_ShutdownEntities();
    MapLoader_Shutdown();
    AssetLoaders_Shutdown();
    DB_Shutdown();
    Hunk_Shutdown();

    printf("=== SUCESSO: TESTE DE ASSETS, XMODELS E MAPA PASSOU! ===\n");
    return 0;
}
