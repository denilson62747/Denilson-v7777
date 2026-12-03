#pragma once

#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Standalone CRC32 & RFC 1950/1951 Zlib Codec (Fase 8)
// Zero dependências externas para portabilidade total ARM64 / Apple / Linux
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

uint32_t BO1_CRC32(const void* data, size_t len);
uint32_t BO1_Adler32(const void* data, size_t len);

// Compacta em formato zlib padrão (RFC 1950: 0x78 0x9C + DEFLATE + Adler32)
int BO1_ZlibCompress(const uint8_t* src, size_t src_len,
                     uint8_t* dst, size_t dst_cap, size_t* out_len);

// Verifica se os bytes iniciais formam um cabecalho zlib RFC 1950 valido (CM=8, FCHECK%31==0, !FDICT)
int BO1_ZlibHasValidHeader(const uint8_t* src, size_t src_len);

// Descompacta fluxo zlib padrão (RFC 1950 + RFC 1951: stored/fixed/dynamic)
int BO1_ZlibDecompress(const uint8_t* src, size_t src_len,
                       uint8_t* dst, size_t dst_cap, size_t* out_len);

// Descompacta fluxo zlib com alocacao dinamica (ideal para IWff onde o cabecalho nao informa uncompressed_size)
int BO1_ZlibDecompressAlloc(const uint8_t* src, size_t src_len,
                            size_t max_out_len,
                            uint8_t** out_buf, size_t* out_len);

#ifdef __cplusplus
}
#endif
