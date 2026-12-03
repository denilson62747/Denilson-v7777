#include "bo1_memory.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/mman.h>
#include <errno.h>

// Endereço base global da arena e limites de segurança
uint8_t* g_engineArenaBase = nullptr;
size_t   g_engineArenaSize = 0;
uint32_t g_arenaPtrInvalidCount = 0;

static size_t s_arenaTotalSize = 0;
static size_t s_hunkLowOffset = 0;
static size_t s_hunkHighOffset = 0;
static int    s_arenaUsesMmap = 0;
static hunkUsed_t s_hunkUsed = { 0, 0 };

static uint32_t HashTagFNV1a(const char* name) {
    if (!name) return 0;
    uint32_t h = 2166136261u;
    for (const unsigned char* p = (const unsigned char*)name; *p; ++p) {
        h ^= *p;
        h *= 16777619u;
    }
    return h;
}

static const char* SafeArenaNamePtr(const char* name) {
    if (!name || !g_engineArenaBase || g_engineArenaSize <= 16) return nullptr;
    uintptr_t base = reinterpret_cast<uintptr_t>(g_engineArenaBase);
    uintptr_t addr = reinterpret_cast<uintptr_t>(name);
    if (addr >= base + 16 && addr < base + g_engineArenaSize) {
        return name;
    }
    return nullptr;
}

LowMemProbeResult Com_ProbeLowMemory() {
    LowMemProbeResult res;
    memset(&res, 0, sizeof(res));

    // Teste de alocação forçada em memória baixa (< 4 GB)
    // Tenta alocar 16 MB em 0x30000000 (768 MB)
    void* desired_low = (void*)0x30000000;
    size_t probe_size = 16 * 1024 * 1024;

    void* mapped = mmap(desired_low, probe_size, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    if (mapped != MAP_FAILED) {
        uintptr_t addr = (uintptr_t)mapped;
        if (addr + probe_size <= 0x100000000ULL) {
            res.low_memory_supported = 1;
            res.probed_address = mapped;
            res.strategy_name = "Native Low-4GB (Linux/Android)";
        } else {
            res.low_memory_supported = 0;
            res.probed_address = mapped;
            res.strategy_name = "High Memory Assigned by Kernel (Fallback Required)";
        }
        munmap(mapped, probe_size);
    } else {
        res.low_memory_supported = 0;
        res.probed_address = nullptr;
        res.strategy_name = "PAGEZERO Protected (iOS Darwin Kernel Standard)";
    }

    return res;
}

int Hunk_Init(size_t arenaSize) {
    if (g_engineArenaBase != nullptr) {
        return 1; // Já inicializado
    }

    if (arenaSize == 0) {
        arenaSize = 128 * 1024 * 1024; // Padrão: 128 MB
    }
    // Limite máximo de 2 GB para garantir endereçamento seguro de 31/32 bits com sinal
    if (arenaSize > 2ULL * 1024ULL * 1024ULL * 1024ULL) {
        fprintf(stderr, "[BO1 MEM] Erro: arenaSize %zu excede o limite de 2 GB para ArenaPtr32.\n", arenaSize);
        return 0;
    }

    // Tentar alocar a arena via mmap anônimo
    int uses_mmap = 1;
    void* mem = mmap(nullptr, arenaSize, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    if (mem == MAP_FAILED) {
        uses_mmap = 0;
        // Fallback para malloc convencional do sistema
        mem = malloc(arenaSize);
        if (!mem) {
            fprintf(stderr, "[BO1 MEM] Erro fatal: Impossível alocar %zu bytes para Arena Hunk.\n", arenaSize);
            return 0;
        }
    }

    g_engineArenaBase = static_cast<uint8_t*>(mem);
    g_engineArenaSize = arenaSize;
    g_arenaPtrInvalidCount = 0;
    s_arenaTotalSize = arenaSize;
    s_arenaUsesMmap = uses_mmap;
    s_hunkLowOffset = 16; // Deixar os primeiros 16 bytes como NULL guard (offset 0 = nullptr)
    s_hunkHighOffset = arenaSize;
    s_hunkUsed.permanent = 0;
    s_hunkUsed.temp = 0;
    memset(g_engineArenaBase, 0, 16);

    printf("[BO1 MEM] Arena Hunk inicializada em %p (Tamanho: %zu MB, Backend: %s)\n",
           g_engineArenaBase, arenaSize / (1024 * 1024), uses_mmap ? "mmap" : "malloc");

    return 1;
}

void Hunk_Shutdown() {
    if (g_engineArenaBase) {
        if (s_arenaUsesMmap) {
            munmap(g_engineArenaBase, s_arenaTotalSize);
        } else {
            free(g_engineArenaBase);
        }
        g_engineArenaBase = nullptr;
        g_engineArenaSize = 0;
        s_arenaTotalSize = 0;
        s_hunkLowOffset = 0;
        s_hunkHighOffset = 0;
        s_arenaUsesMmap = 0;
        s_hunkUsed.permanent = 0;
        s_hunkUsed.temp = 0;
        printf("[BO1 MEM] Arena Hunk liberada.\n");
    }
}

void* Hunk_Alloc(int size, const char* name) {
    return Hunk_AllocLow(size, name);
}

void* Hunk_AllocLow(int size, const char* name) {
    if (!g_engineArenaBase || size <= 0) return nullptr;

    size_t aligned_size = static_cast<size_t>(HUNK_ALIGN(static_cast<size_t>(size)));
    size_t total_needed = aligned_size + sizeof(hunkHeader_t);

    if (total_needed <= sizeof(hunkHeader_t) ||
        total_needed > s_hunkHighOffset ||
        s_hunkLowOffset + total_needed >= s_hunkHighOffset) {
        fprintf(stderr, "[BO1 MEM] Hunk_AllocLow: Hunk Overflow! Requisitado: %zu, Disponível: %zu\n",
                total_needed, (s_hunkHighOffset > s_hunkLowOffset) ? (s_hunkHighOffset - s_hunkLowOffset) : 0);
        return nullptr;
    }

    // Alocar cabeçalho hunkHeader_t (16 bytes exatos)
    hunkHeader_t* hdr = reinterpret_cast<hunkHeader_t*>(g_engineArenaBase + s_hunkLowOffset);
    hdr->magic = HUNK_MAGIC;
    hdr->size = static_cast<int32_t>(aligned_size);
    hdr->name = SafeArenaNamePtr(name);
    hdr->dummy = static_cast<int32_t>(HashTagFNV1a(name));

    void* payload = g_engineArenaBase + s_hunkLowOffset + sizeof(hunkHeader_t);
    memset(payload, 0, aligned_size);

    s_hunkLowOffset += total_needed;
    s_hunkUsed.permanent += (int32_t)total_needed;

    return payload;
}

void* Hunk_AllocHigh(int size, const char* name) {
    if (!g_engineArenaBase || size <= 0) return nullptr;

    size_t aligned_size = static_cast<size_t>(HUNK_ALIGN(static_cast<size_t>(size)));
    size_t total_needed = aligned_size + sizeof(hunkHeader_t);

    if (total_needed <= sizeof(hunkHeader_t) ||
        total_needed > s_hunkHighOffset ||
        s_hunkLowOffset + total_needed >= s_hunkHighOffset) {
        fprintf(stderr, "[BO1 MEM] Hunk_AllocHigh: Hunk Overflow!\n");
        return nullptr;
    }

    s_hunkHighOffset -= total_needed;

    hunkHeader_t* hdr = reinterpret_cast<hunkHeader_t*>(g_engineArenaBase + s_hunkHighOffset);
    hdr->magic = HUNK_MAGIC;
    hdr->size = static_cast<int32_t>(aligned_size);
    hdr->name = SafeArenaNamePtr(name);
    hdr->dummy = static_cast<int32_t>(HashTagFNV1a(name));

    void* payload = g_engineArenaBase + s_hunkHighOffset + sizeof(hunkHeader_t);
    memset(payload, 0, aligned_size);

    s_hunkUsed.temp += (int32_t)total_needed;
    return payload;
}

void* Hunk_AllocateTempMemory(int size) {
    return Hunk_AllocHigh(size, "TempMemory");
}

void Hunk_FreeTempMemory(void* buf) {
    // No Hunk idTech original, temp memory funciona como pilha reversa a partir do topo
    if (!buf || !g_engineArenaBase) return;
    uintptr_t ptr_addr = reinterpret_cast<uintptr_t>(buf);
    uintptr_t min_addr = reinterpret_cast<uintptr_t>(g_engineArenaBase + s_hunkHighOffset + sizeof(hunkHeader_t));
    uintptr_t max_addr = reinterpret_cast<uintptr_t>(g_engineArenaBase + s_arenaTotalSize);
    if (ptr_addr < min_addr || ptr_addr >= max_addr) {
        g_arenaPtrInvalidCount++;
        return;
    }

    uint8_t* ptr = static_cast<uint8_t*>(buf);
    hunkHeader_t* hdr = reinterpret_cast<hunkHeader_t*>(ptr - sizeof(hunkHeader_t));
    if (hdr->magic == HUNK_MAGIC && hdr->size > 0) {
        size_t block_size = static_cast<size_t>(hdr->size) + sizeof(hunkHeader_t);
        if (s_hunkHighOffset + block_size <= s_arenaTotalSize &&
            static_cast<uint8_t*>(ptr - sizeof(hunkHeader_t)) == g_engineArenaBase + s_hunkHighOffset) {
            hdr->magic = 0;
            s_hunkHighOffset += block_size;
            s_hunkUsed.temp -= (int32_t)block_size;
            if (s_hunkUsed.temp < 0) s_hunkUsed.temp = 0;
        }
    }
}

void Hunk_Clear() {
    if (!g_engineArenaBase) return;
    s_hunkLowOffset = 16;
    s_hunkHighOffset = s_arenaTotalSize;
    s_hunkUsed.permanent = 0;
    s_hunkUsed.temp = 0;
}

void Hunk_GetStats(hunkUsed_t* out_stats, size_t* out_total) {
    if (out_stats) *out_stats = s_hunkUsed;
    if (out_total) *out_total = s_arenaTotalSize;
}

size_t Hunk_GetLowMark() {
    return s_hunkLowOffset;
}

int Hunk_ClearToLowMark(size_t mark) {
    if (!g_engineArenaBase || mark < 16 || mark > s_hunkLowOffset || mark >= s_hunkHighOffset) {
        return 0;
    }
    size_t freed_bytes = s_hunkLowOffset - mark;
    if (freed_bytes > 0) {
        memset(g_engineArenaBase + mark, 0, freed_bytes);
        s_hunkLowOffset = mark;
        s_hunkUsed.permanent = static_cast<int32_t>(mark - 16);
    }
    return 1;
}

int Hunk_ValidateIntegrity(uint32_t* out_block_count) {
    if (out_block_count) *out_block_count = 0;
    if (!g_engineArenaBase || s_arenaTotalSize < 16) return 0;

    uint32_t blocks = 0;
    size_t off = 16;
    while (off < s_hunkLowOffset) {
        if (off + sizeof(hunkHeader_t) > s_hunkLowOffset) return 0;
        const hunkHeader_t* hdr = reinterpret_cast<const hunkHeader_t*>(g_engineArenaBase + off);
        if (hdr->magic != HUNK_MAGIC || hdr->size <= 0) return 0;
        size_t step = sizeof(hunkHeader_t) + static_cast<size_t>(hdr->size);
        if (off + step > s_hunkLowOffset) return 0;
        off += step;
        blocks++;
    }
    if (off != s_hunkLowOffset) return 0;

    size_t hoff = s_hunkHighOffset;
    while (hoff < s_arenaTotalSize) {
        if (hoff + sizeof(hunkHeader_t) > s_arenaTotalSize) return 0;
        const hunkHeader_t* hdr = reinterpret_cast<const hunkHeader_t*>(g_engineArenaBase + hoff);
        if (hdr->magic != HUNK_MAGIC || hdr->size <= 0) return 0;
        size_t step = sizeof(hunkHeader_t) + static_cast<size_t>(hdr->size);
        if (hoff + step > s_arenaTotalSize) return 0;
        hoff += step;
        blocks++;
    }
    if (hoff != s_arenaTotalSize) return 0;

    if (out_block_count) *out_block_count = blocks;
    return 1;
}

int ArenaPtr_IsPointerInArena(const void* ptr) {
    if (!ptr || !g_engineArenaBase || g_engineArenaSize <= 16) return 0;
    uintptr_t base = reinterpret_cast<uintptr_t>(g_engineArenaBase);
    uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
    return (addr >= base + 16 && addr < base + g_engineArenaSize) ? 1 : 0;
}

uint32_t ArenaPtr_GetInvalidCount() {
    return g_arenaPtrInvalidCount;
}

void ArenaPtr_ResetInvalidCount() {
    g_arenaPtrInvalidCount = 0;
}
