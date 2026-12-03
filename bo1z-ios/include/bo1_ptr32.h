#ifndef BO1_PTR32_H
#define BO1_PTR32_H

#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — 32-bit Pointer Emulation Layer for ARM64 (LP64)
// ============================================================================

#if !defined(__cplusplus)
#error "Este header requer C++"
#endif

// Endereço base global da Arena de Memória do Motor (até 4 GB alocados em qualquer endereço de 64 bits)
extern "C" uint8_t* g_engineArenaBase;
extern "C" size_t   g_engineArenaSize;
extern "C" uint32_t g_arenaPtrInvalidCount;

namespace bo1_ptr_detail {
    inline uint32_t EncodeOffset(const void* ptr) {
        if (!ptr || !g_engineArenaBase) {
            if (ptr) g_arenaPtrInvalidCount++;
            return 0;
        }
        uintptr_t base = reinterpret_cast<uintptr_t>(g_engineArenaBase);
        uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
        const size_t limit = (g_engineArenaSize > 16) ? g_engineArenaSize : 0x80000000ULL;
        if (addr < base + 16 || (addr - base) >= limit) {
            g_arenaPtrInvalidCount++;
            return 0;
        }
        return static_cast<uint32_t>(addr - base);
    }

    inline bool IsOffsetValid(uint32_t off) {
        if (off < 16 || g_engineArenaBase == nullptr) return false;
        const size_t limit = (g_engineArenaSize > 16) ? g_engineArenaSize : 0x80000000ULL;
        return static_cast<size_t>(off) < limit;
    }
}

template<typename T>
class ArenaPtr {
private:
    uint32_t m_offset; // Sempre 4 bytes, em qualquer compilador (Apple Clang, GCC, MSVC)

public:
    inline ArenaPtr() : m_offset(0) {}
    inline ArenaPtr(decltype(nullptr)) : m_offset(0) {}
    
    // Construtor a partir de ponteiro nativo de 64 bits com validação de limites
    inline ArenaPtr(T* ptr) {
        m_offset = bo1_ptr_detail::EncodeOffset(static_cast<const void*>(ptr));
    }

    // Construtor a partir de offset bruto de 32 bits (usado na leitura de FastFiles)
    inline explicit ArenaPtr(uint32_t raw_offset) : m_offset(raw_offset) {}

    // Acesso ao ponteiro nativo de 64 bits com verificação de limites
    inline T* get() const {
        if (!bo1_ptr_detail::IsOffsetValid(m_offset)) return nullptr;
        return reinterpret_cast<T*>(g_engineArenaBase + m_offset);
    }

    inline uint32_t raw_offset() const { return m_offset; }
    inline bool is_null() const { return m_offset == 0; }
    inline bool is_valid() const { return bo1_ptr_detail::IsOffsetValid(m_offset); }

    // Operadores de desreferenciação
    inline T* operator->() const { return get(); }
    inline T& operator*() const { return *get(); }

    // Conversão implícita para ponteiro C nativo
    inline operator T*() const { return get(); }
    inline explicit operator bool() const { return bo1_ptr_detail::IsOffsetValid(m_offset); }

    // Operadores de comparação
    inline bool operator==(const ArenaPtr<T>& other) const { return m_offset == other.m_offset; }
    inline bool operator!=(const ArenaPtr<T>& other) const { return m_offset != other.m_offset; }
    inline bool operator==(decltype(nullptr)) const { return m_offset == 0; }
    inline bool operator!=(decltype(nullptr)) const { return m_offset != 0; }

    // Atribuição
    inline ArenaPtr<T>& operator=(T* ptr) {
        m_offset = bo1_ptr_detail::EncodeOffset(static_cast<const void*>(ptr));
        return *this;
    }
};

// Especialização para void (não permite operator*)
template<>
class ArenaPtr<void> {
private:
    uint32_t m_offset;

public:
    inline ArenaPtr() : m_offset(0) {}
    inline ArenaPtr(decltype(nullptr)) : m_offset(0) {}
    inline ArenaPtr(void* ptr) {
        m_offset = bo1_ptr_detail::EncodeOffset(ptr);
    }
    inline explicit ArenaPtr(uint32_t raw_offset) : m_offset(raw_offset) {}

    inline void* get() const {
        if (!bo1_ptr_detail::IsOffsetValid(m_offset)) return nullptr;
        return reinterpret_cast<void*>(g_engineArenaBase + m_offset);
    }

    inline uint32_t raw_offset() const { return m_offset; }
    inline bool is_null() const { return m_offset == 0; }
    inline bool is_valid() const { return bo1_ptr_detail::IsOffsetValid(m_offset); }

    inline operator void*() const { return get(); }
    inline explicit operator bool() const { return bo1_ptr_detail::IsOffsetValid(m_offset); }

    inline bool operator==(const ArenaPtr<void>& other) const { return m_offset == other.m_offset; }
    inline bool operator!=(const ArenaPtr<void>& other) const { return m_offset != other.m_offset; }
    inline bool operator==(decltype(nullptr)) const { return m_offset == 0; }
    inline bool operator!=(decltype(nullptr)) const { return m_offset != 0; }

    inline ArenaPtr<void>& operator=(void* ptr) {
        m_offset = bo1_ptr_detail::EncodeOffset(ptr);
        return *this;
    }
};

// Ponteiro Relativo Estrito com base explícita
template<typename T>
struct RelPtr32 {
    uint32_t offset;

    inline T* resolve(const void* base) const {
        if (offset == 0 || !base) return nullptr;
        return reinterpret_cast<T*>(static_cast<const uint8_t*>(base) + offset);
    }
};

// Garantia matemática de que todo ArenaPtr tem rigorosamente 4 bytes
static_assert(sizeof(ArenaPtr<int>) == 4, "ArenaPtr<int> DEVE ter exatamente 4 bytes");
static_assert(sizeof(ArenaPtr<void>) == 4, "ArenaPtr<void> DEVE ter exatamente 4 bytes");
static_assert(sizeof(RelPtr32<char>) == 4, "RelPtr32<char> DEVE ter exatamente 4 bytes");

#endif // BO1_PTR32_H
