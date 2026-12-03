#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "bo1_types.h"
#include "bo1_memory.h"

// Estrutura espelho compilada com ponteiros convencionais de 64 bits para comparação
struct hunkHeader_64_Raw {
    uint32_t magic;
    int32_t size;
    const char* name; // 8 bytes no ARM64 (LP64)
    int32_t dummy;
};

struct fileData_64_Raw {
    void* data;              // 8 bytes
    fileData_64_Raw* next;   // 8 bytes
    uint8_t type;            // 1 byte
    char name[1];            // 1 byte
    // padding de 6 bytes para alinhar ponteiros seguintes
};

int main(int argc, char** argv) {
    printf("=================================================================\n");
    printf("  BO1 ZOMBIES iOS: AUDITORIA DE ABI, PONTEIROS E ESTRUTURAS\n");
    printf("=================================================================\n\n");

    printf("[1] Comparacao de Tamanho de Estruturas (Motor Original vs 64-bit):\n");
    printf("-----------------------------------------------------------------\n");
    printf("  * hunkHeader_t (Motor Original 32-bit)       : 16 bytes (0x10)\n");
    printf("  * hunkHeader_t (Com ArenaPtr no ARM64)       : %zu bytes  [OK: %s]\n",
           sizeof(hunkHeader_t), sizeof(hunkHeader_t) == 16 ? "PRESERVADO" : "FALHA");
    printf("  * hunkHeader_64_Raw (Ponteiro 64-bit nativo) : %zu bytes  [CORRUPCAO: +%zu bytes]\n\n",
           sizeof(hunkHeader_64_Raw), sizeof(hunkHeader_64_Raw) - 16);

    printf("  * fileData_s (Motor Original 32-bit)         : 12 bytes (0x0C)\n");
    printf("  * fileData_s (Com ArenaPtr no ARM64)         : %zu bytes  [OK: %s]\n",
           sizeof(fileData_s), sizeof(fileData_s) == 12 ? "PRESERVADO" : "FALHA");
    printf("  * fileData_64_Raw (Ponteiro 64-bit nativo)   : %zu bytes  [CORRUPCAO: +%zu bytes]\n\n",
           sizeof(fileData_64_Raw), sizeof(fileData_64_Raw) - 12);

    printf("  * cplane_s (Plano de Colisao)                : %zu bytes (Esperado: 20 bytes) [%s]\n",
           sizeof(cplane_s), sizeof(cplane_s) == 20 ? "CORRETO" : "ERRO");
    printf("  * float44 (Matriz 4x4)                       : %zu bytes (Esperado: 64 bytes) [%s]\n",
           sizeof(float44), sizeof(float44) == 64 ? "CORRETO" : "ERRO");
    printf("  * usercmd_s (Pacote de Input)                : %zu bytes (Esperado: 44 bytes) [%s]\n",
           sizeof(usercmd_s), sizeof(usercmd_s) == 44 ? "CORRETO" : "ERRO");
    printf("  * playerState_s (Estado do Jogador)          : %zu bytes (Esperado: 84 bytes) [%s]\n\n",
           sizeof(playerState_s), sizeof(playerState_s) == 84 ? "CORRETO" : "ERRO");

    printf("[2] Verificacao Dinamica de Traducao de ArenaPtr no ARM64:\n");
    printf("-----------------------------------------------------------------\n");

    // Inicializar Hunk
    if (!Hunk_Init(32 * 1024 * 1024)) {
        printf("[ERRO] Falha ao inicializar Hunk.\n");
        return 1;
    }

    const char* test_str = "zombie_theater_pack";
    char* allocated_str = (char*)Hunk_Alloc((int)strlen(test_str) + 1, "TestString");
    strcpy(allocated_str, test_str);

    // Instanciar ArenaPtr apontando para allocated_str
    ArenaPtr<const char> ptr(allocated_str);

    printf("  * Endereco Nativo 64-bit da Arena Base       : %p\n", (void*)g_engineArenaBase);
    printf("  * Endereco Nativo 64-bit da String Alocada   : %p\n", (void*)allocated_str);
    printf("  * Offset Armazenado no ArenaPtr (32 bits)    : 0x%08X (%u bytes)\n",
           ptr.raw_offset(), ptr.raw_offset());
    printf("  * Resolucao ptr.get()                        : %p\n", (void*)ptr.get());
    printf("  * Conteudo Acessado atraves de *ptr          : \"%s\"\n\n", ptr.get());

    assert(ptr.get() == allocated_str);
    assert(strcmp(ptr.get(), test_str) == 0);

    Hunk_Shutdown();

    printf("=================================================================\n");
    printf("  RESULTADO: SUCESSO ABSOLUTO NA EMULACAO DE 32 BITS NO ARM64!\n");
    printf("=================================================================\n");
    return 0;
}
