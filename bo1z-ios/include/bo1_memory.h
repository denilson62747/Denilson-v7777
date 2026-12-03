#pragma once

#include <stdint.h>
#include <stddef.h>
#include "bo1_types.h"

// ============================================================================
// BO1 Zombies iOS — Hunk Memory Allocator & Virtual Memory Prober
// ============================================================================

#define HUNK_MAGIC 0x8953414B // 'KSAK' magic header
#define HUNK_ALIGN(size) (((size) + 15) & ~15)

#ifdef __cplusplus
extern "C" {
#endif

// Resultado da sondagem de memória baixa (< 4GB)
typedef struct {
    int low_memory_supported;     // 1 se o SO permitiu mmap/alocação abaixo de 4GB, 0 caso contrário
    void* probed_address;         // Endereço obtido no teste de alocação fixa
    uintptr_t arena_address;      // Endereço base da Arena de Memória ativa
    size_t arena_size;            // Tamanho total da arena alocada
    const char* strategy_name;    // "Native Low-4GB" ou "Arena-Relative Offset (A16)"
} LowMemProbeResult;

// Inicialização e gerenciamento do subsistema de memória
int Hunk_Init(size_t arenaSize);
void Hunk_Shutdown();
void* Hunk_Alloc(int size, const char* name);
void* Hunk_AllocLow(int size, const char* name);
void* Hunk_AllocHigh(int size, const char* name);
void* Hunk_AllocateTempMemory(int size);
void Hunk_FreeTempMemory(void* buf);
void Hunk_Clear();
void Hunk_GetStats(hunkUsed_t* out_stats, size_t* out_total);
size_t Hunk_GetLowMark();
int  Hunk_ClearToLowMark(size_t mark);
int  Hunk_ValidateIntegrity(uint32_t* out_block_count);
int  ArenaPtr_IsPointerInArena(const void* ptr);
uint32_t ArenaPtr_GetInvalidCount();
void ArenaPtr_ResetInvalidCount();

// Sondagem de memória baixa no dispositivo
LowMemProbeResult Com_ProbeLowMemory();

#ifdef __cplusplus
}
#endif
