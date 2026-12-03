#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "bo1_fastfile.h"
#include "bo1_memory.h"

int main() {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS: TESTE DO CARREGADOR INDEPENDENTE FASTFILE\n");
    printf("=================================================================\n\n");

    // 1. Inicializar memória
    assert(Hunk_Init(64 * 1024 * 1024) == 1);
    DB_Init();

    // 2. Testar geração de FastFile Sintético
    const char* ff_path = "test_zone_unit.ff";
    printf("[1] Criando FastFile Sintetico \"%s\"...\n", ff_path);
    int created = DB_CreateSyntheticFastFile(ff_path, "synthetic_unit_zone");
    assert(created == 1);

    // 3. Testar carregamento do FastFile gerado
    printf("[2] Carregando e Descompactando FastFile no Hunk...\n");
    FastFileStatus status;
    int loaded = DB_LoadFastFile(ff_path, &status);
    assert(loaded == 1);
    assert(status.loaded == 1);
    assert(status.asset_count == 4);
    assert(status.hunk_bytes_consumed > 0);
    printf("  * Status: %u assets carregados, %zu bytes consumidos no Hunk.\n\n",
           status.asset_count, status.hunk_bytes_consumed);

    // 4. Testar busca de assets individuais no registro
    printf("[3] Verificando Indexacao dos Assets:\n");
    XAssetEntry e1, e2, e3, e4;
    assert(DB_FindXAsset(ASSET_TYPE_RAWFILE, "scripts/sp/mod_init.gsc", &e1) == 1);
    assert(strcmp((const char*)e1.header.get(), "main() { level.zombie_round = 1; }") == 0);
    printf("  * RAWFILE: \"scripts/sp/mod_init.gsc\" validado.\n");

    assert(DB_FindXAsset(ASSET_TYPE_MATERIAL, "mc/mtl_zombie_prototype", &e2) == 1);
    printf("  * MATERIAL: \"mc/mtl_zombie_prototype\" validado.\n");

    assert(DB_FindXAsset(ASSET_TYPE_IMAGE, "images/zombie_diffuse", &e3) == 1);
    printf("  * IMAGE: \"images/zombie_diffuse\" validado.\n");

    assert(DB_FindXAsset(ASSET_TYPE_STRINGTABLE, "stringtables/zombie_perks.csv", &e4) == 1);
    printf("  * STRINGTABLE: \"stringtables/zombie_perks.csv\" validado.\n\n");

    // 5. Testar rejeição de arquivos inexistentes ou corrompidos
    printf("[4] Testando Robustez e Rejeicao Graciosa:\n");
    FastFileStatus bad_status;
    int missing = DB_LoadFastFile("zone/non_existent_zombie_map.ff", &bad_status);
    assert(missing == 0);
    printf("  * Arquivo ausente tratado graciosamente sem crash (retornou 0).\n");

    // Criar arquivo com magic corrompido
    FILE* bad_fp = fopen("corrupted.ff", "wb");
    uint32_t bad_magic = 0xDEADBEEF;
    fwrite(&bad_magic, sizeof(uint32_t), 1, bad_fp);
    fclose(bad_fp);

    int corrupt = DB_LoadFastFile("corrupted.ff", &bad_status);
    assert(corrupt == 0);
    printf("  * FastFile com Magic corrompido rejeitado corretamente (retornou 0).\n\n");

    // Limpeza
    remove(ff_path);
    remove("corrupted.ff");
    DB_Shutdown();
    Hunk_Shutdown();

    printf("=================================================================\n");
    printf("  RESULTADO: SUBSISTEMA FASTFILE 100%% VALIDADO NO ARM64!\n");
    printf("=================================================================\n");
    return 0;
}
