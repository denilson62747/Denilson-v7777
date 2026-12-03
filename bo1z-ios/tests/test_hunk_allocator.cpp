#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "bo1_memory.h"

int main() {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS: TESTE DO ALOCADOR HUNK NO ARM64\n");
    printf("=================================================================\n\n");

    // Inicializar Hunk com 64 MB
    if (!Hunk_Init(64 * 1024 * 1024)) {
        printf("[ERRO] Falha ao inicializar Hunk.\n");
        return 1;
    }

    printf("[1] Alocando 250 assets no Low Hunk (Permanente):\n");
    void* ptrs[250];
    for (int i = 0; i < 250; i++) {
        char name[32];
        snprintf(name, sizeof(name), "asset_material_%d", i);
        int alloc_size = 128 + (i % 64);
        ptrs[i] = Hunk_AllocLow(alloc_size, name);
        assert(ptrs[i] != nullptr);

        // Preencher com padrão
        memset(ptrs[i], (uint8_t)(i & 0xFF), alloc_size);
    }
    printf("  * 250 blocos alocados com sucesso no Low Hunk.\n\n");

    printf("[2] Alocando Memoria Temporaria no High Hunk (Pilha Reversa):\n");
    void* temp1 = Hunk_AllocateTempMemory(1024 * 1024); // 1 MB
    assert(temp1 != nullptr);
    printf("  * Bloco Temporario 1 (1 MB) alocado em: %p\n", temp1);

    void* temp2 = Hunk_AllocateTempMemory(2 * 1024 * 1024); // 2 MB
    assert(temp2 != nullptr);
    printf("  * Bloco Temporario 2 (2 MB) alocado em: %p\n", temp2);

    hunkUsed_t stats;
    size_t total_size;
    Hunk_GetStats(&stats, &total_size);
    printf("  * Estatisticas Hunk: Permanente = %d bytes, Temp = %d bytes\n",
           stats.permanent, stats.temp);

    // Liberar blocos temporários na ordem reversa
    Hunk_FreeTempMemory(temp2);
    Hunk_FreeTempMemory(temp1);

    Hunk_GetStats(&stats, &total_size);
    printf("  * Estatisticas Apos Free Temp: Temp = %d bytes (Esperado: 0)\n\n", stats.temp);
    assert(stats.temp == 0);

    // Validar integridade dos primeiros 250 blocos
    printf("[3] Verificando Integridade dos Dados:\n");
    for (int i = 0; i < 250; i++) {
        int alloc_size = 128 + (i % 64);
        uint8_t expected = (uint8_t)(i & 0xFF);
        uint8_t* byte_ptr = static_cast<uint8_t*>(ptrs[i]);
        for (int k = 0; k < alloc_size; k++) {
            if (byte_ptr[k] != expected) {
                printf("[ERRO] Corrupcao de memoria detectada no bloco %d offset %d!\n", i, k);
                return 1;
            }
        }
    }
    printf("  * Todos os 250 blocos verificados sem nenhuma corrupcao!\n\n");

    Hunk_Shutdown();

    printf("=================================================================\n");
    printf("  RESULTADO: HUNK ALLOCATOR TOTALMENTE FUNCIONAL NO ARM64!\n");
    printf("=================================================================\n");
    return 0;
}
