#include "bo1_zlib.h"
#include "bo1_memory.h"
#include "bo1_fastfile.h"
#include "bo1_ios_import.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void WriteCorruptFile(const char* path, const void* data, size_t len) {
    FILE* f = fopen(path, "wb");
    assert(f != nullptr);
    fwrite(data, 1, len, f);
    fclose(f);
}

int main(void) {
    printf("=== TESTE FASE 8: ZLIB, CRC32, FASTFILE V2, GRAFO DE REFS E IMPORTADOR iOS ===\n");

    // 1. Teste CRC32 e Zlib roundtrip
    const char* sample_text =
        "BO1 Zombies iOS ARM64 Zlib & CRC32 Integrity Check! "
        "BO1 Zombies iOS ARM64 Zlib & CRC32 Integrity Check! "
        "Repeated blocks should compress nicely via RFC 1950/1951.";
    size_t slen = strlen(sample_text) + 1;

    uint32_t crc1 = BO1_CRC32(sample_text, slen);
    uint32_t crc2 = BO1_CRC32(sample_text, slen);
    assert(crc1 != 0 && crc1 == crc2);

    uint8_t comp[512];
    uint8_t decomp[512];
    size_t comp_len = 0, decomp_len = 0;
    assert(BO1_ZlibCompress((const uint8_t*)sample_text, slen, comp, sizeof(comp), &comp_len) == 1);
    assert(comp_len > 6 && comp[0] == 0x78);
    assert(BO1_ZlibDecompress(comp, comp_len, decomp, sizeof(decomp), &decomp_len) == 1);
    assert(decomp_len == slen);
    assert(memcmp(decomp, sample_text, slen) == 0);

    // Corromper payload comprimido deve falhar na descompressão (Adler32 ou stream inválido)
    comp[comp_len / 2] ^= 0xFF;
    assert(BO1_ZlibDecompress(comp, comp_len, decomp, sizeof(decomp), &decomp_len) == 0);
    printf("  [OK] CRC32 + Zlib Compress/Decompress e deteccao de stream corrompido.\n");

    // 2. Inicializar Hunk & DB
    assert(Hunk_Init(32 * 1024 * 1024) == 1);
    DB_Init();

    const char* ff_valid = "/tmp/bo1_p8_valid_zlib.ff";
    assert(DB_CreateSyntheticFastFileEx(ff_valid, "zone_v2_test", 1, nullptr, 0) == 1);

    FastFileValidationResult vres;
    assert(DB_ValidateFastFileHeader(ff_valid, &vres) == 1);
    assert(vres.status == FF_VALID_OK);
    assert(vres.magic == FASTFILE_MAGIC);
    assert(vres.version == FASTFILE_VERSION);
    assert(vres.is_compressed == 1);
    assert(vres.is_synthetic == 1);
    assert(vres.computed_crc32 == vres.expected_crc32);

    FastFileStatus fstat;
    assert(DB_LoadFastFile(ff_valid, &fstat) == 1);
    assert(fstat.loaded == 1);
    assert(fstat.was_compressed == 1);
    assert(fstat.asset_count == 4);
    printf("  [OK] FastFile comprimido em Zlib carregado e verificado por CRC32.\n");

    // 3. Testes negativos do validador de cabeçalho
    assert(DB_ValidateFastFileHeader("/tmp/nao_existe_bo1_p8.ff", &vres) == 0);
    assert(vres.status == FF_ERR_NOT_FOUND);

    // Magic inválido
    FastFileHeader bad_hdr = { 0x12345678, FASTFILE_VERSION, 0, 1, 16, 16 };
    uint8_t buf_bad[64];
    memset(buf_bad, 0, sizeof(buf_bad));
    memcpy(buf_bad, &bad_hdr, sizeof(bad_hdr));
    const char* ff_bad_magic = "/tmp/bo1_p8_bad_magic.ff";
    WriteCorruptFile(ff_bad_magic, buf_bad, sizeof(buf_bad));
    assert(DB_ValidateFastFileHeader(ff_bad_magic, &vres) == 0);
    assert(vres.status == FF_ERR_BAD_MAGIC);

    // Versão incompatível
    FastFileHeader bad_ver = { FASTFILE_MAGIC, 999, 0, 1, 16, 16 };
    memcpy(buf_bad, &bad_ver, sizeof(bad_ver));
    const char* ff_bad_ver = "/tmp/bo1_p8_bad_ver.ff";
    WriteCorruptFile(ff_bad_ver, buf_bad, sizeof(buf_bad));
    assert(DB_ValidateFastFileHeader(ff_bad_ver, &vres) == 0);
    assert(vres.status == FF_ERR_UNSUPPORTED_VERSION);

    // Arquivo truncado
    FastFileHeader trunc_hdr = { FASTFILE_MAGIC, FASTFILE_VERSION, FF_FLAG_HAS_CRC32, 1, 200, 200 };
    const char* ff_trunc = "/tmp/bo1_p8_trunc.ff";
    WriteCorruptFile(ff_trunc, &trunc_hdr, sizeof(trunc_hdr));
    assert(DB_ValidateFastFileHeader(ff_trunc, &vres) == 0);
    assert(vres.status == FF_ERR_BOUNDS_OVERFLOW);

    // CRC32 adulterado em cópia do ff_valid
    FILE* f_in = fopen(ff_valid, "rb");
    assert(f_in != nullptr);
    fseek(f_in, 0, SEEK_END);
    long sz = ftell(f_in);
    rewind(f_in);
    uint8_t* raw_ff = (uint8_t*)malloc((size_t)sz);
    assert(raw_ff != nullptr);
    fread(raw_ff, 1, (size_t)sz, f_in);
    fclose(f_in);
    raw_ff[sizeof(FastFileHeader) + 2] ^= 0x55; // corromper byte no payload
    const char* ff_crc_bad = "/tmp/bo1_p8_crc_bad.ff";
    WriteCorruptFile(ff_crc_bad, raw_ff, (size_t)sz);
    assert(DB_ValidateFastFileHeader(ff_crc_bad, &vres) == 0);
    assert(vres.status == FF_ERR_CRC_MISMATCH);
    free(raw_ff);
    printf("  [OK] Validacao negativa aprovada (NOT_FOUND, BAD_MAGIC, VERSION, BOUNDS, CRC_MISMATCH).\n");

    // 4. Teste do Grafo de Referências Cruzadas (válida, ausente, ciclo)
    assert(DB_RegisterXAsset(ASSET_TYPE_XMODEL, "xmodel/test_p", "P", 2) == 1);
    assert(DB_RegisterXAsset(ASSET_TYPE_MATERIAL, "mc/test_m", "M", 2) == 1);
    assert(DB_RegisterXAsset(ASSET_TYPE_IMAGE, "images/test_i", "I", 2) == 1);
    assert(DB_AddAssetRef(ASSET_TYPE_XMODEL, "xmodel/test_p", ASSET_TYPE_MATERIAL, "mc/test_m") == 1);
    assert(DB_AddAssetRef(ASSET_TYPE_MATERIAL, "mc/test_m", ASSET_TYPE_IMAGE, "images/test_i") == 1);

    uint32_t res_cnt = 0, miss_cnt = 0, cyc_cnt = 0;
    assert(DB_ResolveDependencies(&res_cnt, &miss_cnt, &cyc_cnt) == 1);
    assert(res_cnt == 2 && miss_cnt == 0 && cyc_cnt == 0);

    XAssetRefInfo refs[4];
    assert(DB_GetAssetRefs(ASSET_TYPE_XMODEL, "xmodel/test_p", refs, 4) == 1);
    assert(refs[0].resolved == 1);

    // Inserir referência ausente e depois ciclo
    assert(DB_AddAssetRef(ASSET_TYPE_MATERIAL, "mc/test_m", ASSET_TYPE_IMAGE, "images/missing_tex") == 1);
    assert(DB_ResolveDependencies(&res_cnt, &miss_cnt, &cyc_cnt) == 0);
    assert(miss_cnt == 1);

    assert(DB_AddAssetRef(ASSET_TYPE_IMAGE, "images/test_i", ASSET_TYPE_XMODEL, "xmodel/test_p") == 1);
    assert(DB_ResolveDependencies(&res_cnt, &miss_cnt, &cyc_cnt) == 0);
    assert(cyc_cnt >= 1);
    printf("  [OK] Grafo de referencias cruzadas detectou resolucao, ausencia e ciclos.\n");

    // 5. Teste do Importador iOS Files (cópia + varredura + rejeição de inválido)
    Import_SetDocumentsDirectory("/tmp/bo1_p8_docs_test");
    BO1ImportedFileInfo imp_info;
    assert(Import_CopyLegitimateFastFile(ff_bad_magic, "invalido.ff", &imp_info) == 0);
    assert(Import_CopyLegitimateFastFile(ff_valid, "imported_zone.ff", &imp_info) == 1);
    assert(imp_info.valid_header == 1);
    assert(imp_info.is_compressed == 1);

    BO1ImportedFileInfo scanned[8];
    uint32_t found = Import_ScanZoneDirectory(scanned, 8);
    assert(found >= 1);
    printf("  [OK] Importador iOS Files validou, copiou e escaneou zona importada.\n");

    // Limpeza temporária TAff
    remove(ff_valid);
    remove(ff_bad_magic);
    remove(ff_bad_ver);
    remove(ff_trunc);
    remove(ff_crc_bad);
    remove("/tmp/bo1_p8_docs_test/zone/imported_zone.ff");
    rmdir("/tmp/bo1_p8_docs_test/zone");
    rmdir("/tmp/bo1_p8_docs_test");

    // 6. Testes da variante BO1 PC IWff (0x66665749 = "IWff" em Little-Endian)
    printf("  [6] Testando variante BO1 PC IWff (IWffu100 / IWff0100) + XFile T5...\n");

    // 6a. Testar BO1_ZlibDecompressAlloc com bloco stored + trailing padding
    {
        const uint8_t raw_msg[] = "StoredZlibCheck";
        const uint16_t mlen = (uint16_t)(sizeof(raw_msg) - 1u);
        uint32_t adler = BO1_Adler32(raw_msg, mlen);
        uint8_t stored_zlib[64];
        size_t p = 0;
        stored_zlib[p++] = 0x78;
        stored_zlib[p++] = 0x01;
        stored_zlib[p++] = 0x01; // BFINAL=1, BTYPE=00 (stored)
        stored_zlib[p++] = (uint8_t)(mlen & 0xFFu);
        stored_zlib[p++] = (uint8_t)((mlen >> 8) & 0xFFu);
        uint16_t nlen = (uint16_t)(~mlen);
        stored_zlib[p++] = (uint8_t)(nlen & 0xFFu);
        stored_zlib[p++] = (uint8_t)((nlen >> 8) & 0xFFu);
        memcpy(stored_zlib + p, raw_msg, mlen); p += mlen;
        stored_zlib[p++] = (uint8_t)((adler >> 24) & 0xFFu);
        stored_zlib[p++] = (uint8_t)((adler >> 16) & 0xFFu);
        stored_zlib[p++] = (uint8_t)((adler >> 8) & 0xFFu);
        stored_zlib[p++] = (uint8_t)(adler & 0xFFu);
        stored_zlib[p++] = 0x00; // padding extra apos Adler32
        stored_zlib[p++] = 0x00;

        uint8_t* dyn_out = nullptr;
        size_t dyn_len = 0;
        assert(BO1_ZlibDecompressAlloc(stored_zlib, p, 4096, &dyn_out, &dyn_len) == 1);
        assert(dyn_len == mlen);
        assert(memcmp(dyn_out, raw_msg, mlen) == 0);
        free(dyn_out);
    }

    // 6b. IWffu100 v473 (0x1D9) sintetico valido + carregamento XFile/RawFiles
    DB_UnloadFastFile(nullptr);
    const char* iwff_u473 = "/tmp/bo1_iwffu100_v473.ff";
    assert(DB_CreateSyntheticIWffFastFile(iwff_u473, "common_zombie_synth", 0, FASTFILE_IWFF_VER_T5_RETAIL) == 1);

    // Verificar ordem real dos bytes: 'I','W','f','f' => 0x66665749 em uint32 LE
    {
        FILE* f_chk = fopen(iwff_u473, "rb");
        assert(f_chk != nullptr);
        uint8_t first8[8];
        assert(fread(first8, 1, 8, f_chk) == 8);
        fclose(f_chk);
        assert(memcmp(first8, "IWffu100", 8) == 0);
        uint32_t le_prefix = 0;
        memcpy(&le_prefix, first8, 4);
        assert(le_prefix == FASTFILE_IWFF_PREFIX_LE);
        assert(le_prefix == 0x66665749u);
    }

    assert(DB_ValidateFastFileHeader(iwff_u473, &vres) == 1);
    assert(vres.status == FF_VALID_OK);
    assert(vres.variant == FF_VARIANT_IWFF_UNSIGNED);
    assert(vres.magic == 0x66665749u);
    assert(strcmp(vres.magic_str, "IWffu100") == 0);
    assert(vres.version == 473u);
    assert(vres.is_compressed == 1);
    assert(vres.xfile_size > 0);
    assert(vres.script_string_count == 2);
    assert(vres.depend_count == 1);
    assert(vres.asset_count == 2);

    assert(DB_LoadFastFile(iwff_u473, &fstat) == 1);
    assert(fstat.loaded == 1);
    assert(fstat.variant == FF_VARIANT_IWFF_UNSIGNED);
    assert(fstat.version == 473u);
    assert(fstat.asset_count == 2);
    assert(fstat.zone_asset_count == 2);
    assert(fstat.script_string_count == 2);
    assert(fstat.depend_count == 1);
    assert(fstat.hunk_bytes_consumed > 0);

    XAssetEntry rf_entry;
    assert(DB_FindXAsset(ASSET_TYPE_RAWFILE, "scripts/sp/t5_iwff_probe.gsc", &rf_entry) == 1);
    assert(strcmp((const char*)rf_entry.header.get(), "main() { level.iwff_t5_synthetic = 1; }") == 0);
    assert(DB_FindXAsset(ASSET_TYPE_RAWFILE, "stringtables/t5_iwff_info.csv", &rf_entry) == 1);

    // 6c. IWff0100 v453 nao criptografado (stream zlib plano)
    const char* iwff_s453 = "/tmp/bo1_iwff0100_v453_plain.ff";
    assert(DB_CreateSyntheticIWffFastFile(iwff_s453, "common_synth", 1, FASTFILE_IWFF_VER_T5_BETA) == 1);
    assert(DB_ValidateFastFileHeader(iwff_s453, &vres) == 1);
    assert(vres.variant == FF_VARIANT_IWFF_SIGNED);
    assert(strcmp(vres.magic_str, "IWff0100") == 0);
    assert(vres.version == 453u);

    // 6d. IWff0100 v473 assinado/cifrado (simulacao de bloco auth/Salsa20 sem zlib plano em 0x0C)
    const char* iwff_enc = "/tmp/bo1_iwff0100_encrypted.ff";
    {
        uint8_t enc_sample[64];
        memset(enc_sample, 0xA5, sizeof(enc_sample));
        memcpy(enc_sample, "IWff0100", 8);
        uint32_t ver = 473u;
        memcpy(enc_sample + 8, &ver, 4);
        // 0x0C nao inicia com cabecalho zlib RFC 1950 (simula bloco RSA/Salsa20)
        enc_sample[12] = 0xDE;
        enc_sample[13] = 0xAD;
        enc_sample[14] = 0xBE;
        enc_sample[15] = 0xEF;
        WriteCorruptFile(iwff_enc, enc_sample, sizeof(enc_sample));
    }
    assert(DB_ValidateFastFileHeader(iwff_enc, &vres) == 0);
    assert(vres.status == FF_ERR_ENCRYPTED_OR_SIGNED);
    assert(vres.variant == FF_VARIANT_IWFF_SIGNED);
    assert(vres.magic == 0x66665749u);
    assert(vres.version == 473u);
    assert(vres.is_encrypted_or_signed == 1);

    // 6e. IWff Big-Endian (console) e versao nao suportada
    const char* iwff_be = "/tmp/bo1_iwff_be.ff";
    {
        uint8_t be_sample[32];
        memset(be_sample, 0, sizeof(be_sample));
        memcpy(be_sample, "IWff0100", 8);
        uint32_t be_ver = 0xD9010000u; // 473 em Big-Endian
        memcpy(be_sample + 8, &be_ver, 4);
        WriteCorruptFile(iwff_be, be_sample, sizeof(be_sample));
    }
    assert(DB_ValidateFastFileHeader(iwff_be, &vres) == 0);
    assert(vres.status == FF_ERR_UNSUPPORTED_ENDIAN);

    const char* iwff_old_ver = "/tmp/bo1_iwff_cod4.ff";
    {
        uint8_t old_sample[32];
        memset(old_sample, 0, sizeof(old_sample));
        memcpy(old_sample, "IWffu100", 8);
        uint32_t cod4_ver = 5u;
        memcpy(old_sample + 8, &cod4_ver, 4);
        WriteCorruptFile(iwff_old_ver, old_sample, sizeof(old_sample));
    }
    assert(DB_ValidateFastFileHeader(iwff_old_ver, &vres) == 0);
    assert(vres.status == FF_ERR_UNSUPPORTED_VERSION);

    // 6f. Testar importador iOS e diagnostico completo (valid_header != loaded_into_engine)
    Import_SetDocumentsDirectory("/tmp/bo1_p8_iwff_docs");
    assert(Import_CopyLegitimateFastFile(iwff_enc, "common_encrypted.ff", &imp_info) == 0);
    assert(imp_info.valid_header == 0);
    assert(imp_info.loaded_into_engine == 0);
    assert(imp_info.decompressed_ok == 0);
    assert(imp_info.magic == 0x66665749u);
    assert(strcmp(imp_info.magic_str, "IWff0100") == 0);
    assert(imp_info.version == 473u);
    assert(strstr(imp_info.protection_type, "Assinado/Cifrado") != nullptr);

    assert(Import_CopyLegitimateFastFile(iwff_u473, "common_zombie_test.ff", &imp_info) == 1);
    assert(imp_info.valid_header == 1);
    assert(imp_info.decompressed_ok == 1);
    assert(imp_info.version == 473u);
    assert(imp_info.asset_count == 2);
    assert(imp_info.loaded_asset_count == 0);
    assert(imp_info.loaded_into_engine == 0); // Reconhecer cabecalho NAO marca como carregado!
    assert(strcmp(imp_info.magic_str, "IWffu100") == 0);

    DB_UnloadFastFile(nullptr);
    FastFileStatus iwff_load_stat;
    assert(DB_LoadFastFile(imp_info.filepath, &iwff_load_stat) == 1);
    assert(iwff_load_stat.loaded == 1);
    assert(iwff_load_stat.asset_count == 2);
    Import_ApplyLoadOutcome(&imp_info, 1, &iwff_load_stat, "Carregado no teste unitario.");
    assert(imp_info.loaded_into_engine == 1);
    assert(imp_info.loaded_asset_count == 2);

    // 6g. IWffu100 com cabecalho/XAssetList validos, porem apenas pool T5 nao decodificavel (0x04 XModel):
    // Cabecalho eh reconhecido e descompactado, MAS DB_LoadFastFile NAO considera carregado!
    const char* iwff_unsupported_pool = "/tmp/bo1_iwffu100_pool_only.ff";
    {
        uint8_t raw_zone[256];
        memset(raw_zone, 0, sizeof(raw_zone));
        T5XFileHeader xf;
        memset(&xf, 0, sizeof(xf));
        T5XAssetListHeader al;
        al.stringCount = 0;
        al.stringsPtr = 0;
        al.dependCount = 0;
        al.dependsPtr = 0;
        al.assetCount = 2;
        al.assetsPtr = 0xFFFFFFFFu;
        size_t body_off = sizeof(T5XFileHeader);
        memcpy(raw_zone + body_off, &al, sizeof(al)); body_off += sizeof(al);
        uint32_t t5_xmodel = 0x04u;
        uint32_t ptr_in = 0xFFFFFFFFu;
        for (int k = 0; k < 2; k++) {
            memcpy(raw_zone + body_off, &t5_xmodel, 4u); body_off += 4u;
            memcpy(raw_zone + body_off, &ptr_in, 4u); body_off += 4u;
        }
        xf.size = (uint32_t)(body_off - sizeof(T5XFileHeader));
        xf.blockSize[5] = xf.size;
        memcpy(raw_zone, &xf, sizeof(xf));

        uint8_t comp_pool[512];
        size_t comp_pool_len = 0;
        assert(BO1_ZlibCompress(raw_zone, body_off, comp_pool, sizeof(comp_pool), &comp_pool_len) == 1);

        FILE* fp = fopen(iwff_unsupported_pool, "wb");
        assert(fp != nullptr);
        IWffFileHeader hdr;
        memcpy(hdr.magic, "IWffu100", 8u);
        hdr.version = FASTFILE_IWFF_VER_T5_RETAIL;
        fwrite(&hdr, sizeof(hdr), 1, fp);
        fwrite(comp_pool, comp_pool_len, 1, fp);
        fclose(fp);
    }

    BO1ImportedFileInfo pool_info;
    assert(Import_InspectFastFile(iwff_unsupported_pool, &pool_info) == 1);
    assert(pool_info.valid_header == 1);
    assert(pool_info.decompressed_ok == 1);
    assert(pool_info.asset_count == 2);
    assert(pool_info.loaded_into_engine == 0);

    FastFileStatus pool_stat;
    assert(DB_LoadFastFile(iwff_unsupported_pool, &pool_stat) == 0);
    assert(pool_stat.loaded == 0);
    assert(pool_stat.asset_count == 0);
    assert(pool_stat.zone_asset_count == 2);
    assert(pool_stat.validation_status == FF_ERR_NO_SUPPORTED_ASSETS);

    Import_ApplyLoadOutcome(&pool_info, 0, &pool_stat, nullptr);
    assert(pool_info.loaded_into_engine == 0);
    assert(pool_info.loaded_asset_count == 0);

    remove(iwff_u473);
    remove(iwff_s453);
    remove(iwff_enc);
    remove(iwff_be);
    remove(iwff_old_ver);
    remove(iwff_unsupported_pool);
    remove("/tmp/bo1_p8_iwff_docs/zone/common_zombie_test.ff");
    rmdir("/tmp/bo1_p8_iwff_docs/zone");
    rmdir("/tmp/bo1_p8_iwff_docs");
    printf("  [OK] Suporte dual FastFile (TAff v417 preservado + BO1 PC IWff 0x66665749 + diagnostico) validado.\n");

    DB_Shutdown();
    Hunk_Shutdown();
    printf("=== SUCESSO: TESTE FASTFILE V2 (TAff + IWff) & INTEGRIDADE PASSOU! ===\n");
    return 0;
}
