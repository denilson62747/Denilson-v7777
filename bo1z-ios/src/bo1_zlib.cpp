#include "bo1_zlib.h"
#include <stdlib.h>
#include <string.h>

uint32_t BO1_CRC32(const void* data, size_t len) {
    if (!data && len > 0) return 0;
    const uint8_t* p = (const uint8_t*)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (int b = 0; b < 8; b++) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

uint32_t BO1_Adler32(const void* data, size_t len) {
    const uint8_t* p = (const uint8_t*)data;
    uint32_t s1 = 1, s2 = 0;
    for (size_t i = 0; i < len; i++) {
        s1 = (s1 + p[i]) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    return (s2 << 16) | s1;
}

// ============================================================================
// Bit writer for RFC 1951 DEFLATE (Fixed Huffman + LZ77 match finder)
// ============================================================================

typedef struct {
    uint8_t* dst;
    size_t cap;
    size_t byte_pos;
    uint32_t bit_buf;
    int bit_count;
} BitWriter;

static int BW_FlushBits(BitWriter* bw, int flush_all) {
    while (bw->bit_count >= 8 || (flush_all && bw->bit_count > 0)) {
        if (bw->byte_pos >= bw->cap) return 0;
        bw->dst[bw->byte_pos++] = (uint8_t)(bw->bit_buf & 0xFFu);
        bw->bit_buf >>= 8;
        bw->bit_count -= (bw->bit_count >= 8) ? 8 : bw->bit_count;
    }
    return 1;
}

static int BW_WriteBits(BitWriter* bw, uint32_t val, int nbits) {
    bw->bit_buf |= (val << bw->bit_count);
    bw->bit_count += nbits;
    return BW_FlushBits(bw, 0);
}

static int BW_WriteBitsRev(BitWriter* bw, uint32_t code, int nbits) {
    uint32_t rev = 0;
    for (int i = 0; i < nbits; i++) {
        rev = (rev << 1) | ((code >> i) & 1u);
    }
    return BW_WriteBits(bw, rev, nbits);
}

static int EncodeFixedLiteral(BitWriter* bw, uint32_t sym) {
    if (sym <= 143) {
        return BW_WriteBitsRev(bw, 0x30u + sym, 8);
    } else if (sym <= 255) {
        return BW_WriteBitsRev(bw, 0x190u + (sym - 144u), 9);
    } else if (sym <= 279) {
        return BW_WriteBitsRev(bw, sym - 256u, 7);
    } else {
        return BW_WriteBitsRev(bw, 0xC0u + (sym - 280u), 8);
    }
}

static const uint16_t kLenBase[29] = {
    3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,
    35,43,51,59,67,83,99,115,131,163,195,227,258
};
static const uint8_t kLenExtra[29] = {
    0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,
    3,3,3,3,4,4,4,4,5,5,5,5,0
};
static const uint16_t kDistBase[30] = {
    1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,
    257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577
};
static const uint8_t kDistExtra[30] = {
    0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,
    7,7,8,8,9,9,10,10,11,11,12,12,13,13
};

static int EncodeMatch(BitWriter* bw, int len, int dist) {
    int lcode = 0;
    for (int i = 28; i >= 0; i--) {
        if (len >= kLenBase[i]) { lcode = i; break; }
    }
    if (!EncodeFixedLiteral(bw, (uint32_t)(257 + lcode))) return 0;
    if (kLenExtra[lcode] > 0) {
        if (!BW_WriteBits(bw, (uint32_t)(len - kLenBase[lcode]), kLenExtra[lcode])) return 0;
    }
    int dcode = 0;
    for (int i = 29; i >= 0; i--) {
        if (dist >= kDistBase[i]) { dcode = i; break; }
    }
    if (!BW_WriteBitsRev(bw, (uint32_t)dcode, 5)) return 0;
    if (kDistExtra[dcode] > 0) {
        if (!BW_WriteBits(bw, (uint32_t)(dist - kDistBase[dcode]), kDistExtra[dcode])) return 0;
    }
    return 1;
}

int BO1_ZlibCompress(const uint8_t* src, size_t src_len,
                     uint8_t* dst, size_t dst_cap, size_t* out_len) {
    if (!dst || dst_cap < 8 || (!src && src_len > 0)) return 0;

    // Cabeçalho zlib RFC 1950 (CM=8, CINFO=7 => 0x78, FLEVEL=2, FCHECK => 0x9C)
    dst[0] = 0x78;
    dst[1] = 0x9C;

    BitWriter bw;
    bw.dst = dst;
    bw.cap = dst_cap;
    bw.byte_pos = 2;
    bw.bit_buf = 0;
    bw.bit_count = 0;

    // Bloco único BFINAL=1, BTYPE=01 (Fixed Huffman)
    if (!BW_WriteBits(&bw, 1u, 1) || !BW_WriteBits(&bw, 1u, 2)) return 0;

    size_t pos = 0;
    while (pos < src_len) {
        int best_len = 0;
        int best_dist = 0;
        size_t max_back = pos < 4096 ? pos : 4096;
        size_t max_match = (src_len - pos) < 258 ? (src_len - pos) : 258;

        if (max_match >= 3) {
            for (size_t d = 1; d <= max_back; d++) {
                if (src[pos - d] != src[pos] || src[pos - d + 1] != src[pos + 1] || src[pos - d + 2] != src[pos + 2]) {
                    continue;
                }
                int cur = 3;
                while ((size_t)cur < max_match && src[pos - d + (size_t)cur] == src[pos + (size_t)cur]) {
                    cur++;
                }
                if (cur > best_len) {
                    best_len = cur;
                    best_dist = (int)d;
                    if (best_len >= 64) break;
                }
            }
        }

        if (best_len >= 3) {
            if (!EncodeMatch(&bw, best_len, best_dist)) return 0;
            pos += (size_t)best_len;
        } else {
            if (!EncodeFixedLiteral(&bw, src[pos])) return 0;
            pos++;
        }
    }

    if (!EncodeFixedLiteral(&bw, 256u)) return 0; // EOB
    if (!BW_FlushBits(&bw, 1)) return 0;

    if (bw.byte_pos + 4 > dst_cap) return 0;
    uint32_t adler = BO1_Adler32(src, src_len);
    dst[bw.byte_pos++] = (uint8_t)((adler >> 24) & 0xFFu);
    dst[bw.byte_pos++] = (uint8_t)((adler >> 16) & 0xFFu);
    dst[bw.byte_pos++] = (uint8_t)((adler >> 8) & 0xFFu);
    dst[bw.byte_pos++] = (uint8_t)(adler & 0xFFu);

    if (out_len) *out_len = bw.byte_pos;
    return 1;
}

// ============================================================================
// RFC 1951 Inflate Decoder (Stored, Fixed Huffman, Dynamic Huffman)
// ============================================================================

#define MAX_BITS 15
#define MAX_LCODES 288
#define MAX_DCODES 32

typedef struct {
    const uint8_t* src;
    size_t len;
    size_t byte_pos;
    uint32_t bit_buf;
    int bit_count;
} BitReader;

static int BR_Ensure(BitReader* br, int nbits) {
    while (br->bit_count < nbits) {
        if (br->byte_pos >= br->len) return 0;
        br->bit_buf |= ((uint32_t)br->src[br->byte_pos++]) << br->bit_count;
        br->bit_count += 8;
    }
    return 1;
}

static int BR_ReadBits(BitReader* br, int nbits, uint32_t* out_val) {
    if (nbits == 0) { *out_val = 0; return 1; }
    if (!BR_Ensure(br, nbits)) return 0;
    *out_val = br->bit_buf & ((1u << nbits) - 1u);
    br->bit_buf >>= nbits;
    br->bit_count -= nbits;
    return 1;
}

static void BR_AlignByte(BitReader* br) {
    int discard = br->bit_count & 7;
    br->bit_buf >>= discard;
    br->bit_count -= discard;
    if (br->bit_count >= 8) {
        size_t unread_bytes = (size_t)(br->bit_count / 8);
        if (unread_bytes <= br->byte_pos) {
            br->byte_pos -= unread_bytes;
        }
        br->bit_buf = 0;
        br->bit_count = 0;
    }
}

typedef struct {
    int16_t count[MAX_BITS + 1];
    int16_t symbol[MAX_LCODES];
} HuffTree;

static int BuildHuffTree(HuffTree* tree, const uint8_t* lengths, int num_syms) {
    int offs[MAX_BITS + 1];
    memset(tree->count, 0, sizeof(tree->count));
    for (int i = 0; i < num_syms; i++) {
        if (lengths[i] > MAX_BITS) return 0;
        tree->count[lengths[i]]++;
    }
    if (tree->count[0] == num_syms) return 1;

    int left = 1;
    for (int len = 1; len <= MAX_BITS; len++) {
        left <<= 1;
        left -= tree->count[len];
        if (left < 0) return 0;
    }

    offs[1] = 0;
    for (int len = 1; len < MAX_BITS; len++) {
        offs[len + 1] = offs[len] + tree->count[len];
    }

    for (int sym = 0; sym < num_syms; sym++) {
        if (lengths[sym] != 0) {
            tree->symbol[offs[lengths[sym]]++] = (int16_t)sym;
        }
    }
    return 1;
}

static int DecodeSymbol(BitReader* br, const HuffTree* tree, int* out_sym) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= MAX_BITS; len++) {
        uint32_t bit = 0;
        if (!BR_ReadBits(br, 1, &bit)) return 0;
        code |= (int)bit;
        int cnt = tree->count[len];
        if (code - cnt < first) {
            *out_sym = tree->symbol[index + (code - first)];
            return 1;
        }
        index += cnt;
        first += cnt;
        first <<= 1;
        code <<= 1;
    }
    return 0;
}

typedef struct {
    uint8_t* data;
    size_t cap;
    size_t max_cap;
    size_t pos;
    int owns_buf;
} OutBuf;

static int OutBuf_Ensure(OutBuf* ob, size_t extra) {
    if (ob->pos + extra <= ob->cap) return 1;
    if (!ob->owns_buf || ob->pos + extra > ob->max_cap) return 0;
    size_t new_cap = ob->cap ? ob->cap : 4096u;
    while (new_cap < ob->pos + extra) {
        if (new_cap >= ob->max_cap / 2u) {
            new_cap = ob->max_cap;
            break;
        }
        new_cap *= 2u;
    }
    if (new_cap < ob->pos + extra) return 0;
    uint8_t* next = (uint8_t*)realloc(ob->data, new_cap);
    if (!next) return 0;
    ob->data = next;
    ob->cap = new_cap;
    return 1;
}

static int DecodeCodes(BitReader* br, const HuffTree* lit_tree, const HuffTree* dist_tree, OutBuf* ob) {
    for (;;) {
        int sym = 0;
        if (!DecodeSymbol(br, lit_tree, &sym)) return 0;
        if (sym < 256) {
            if (!OutBuf_Ensure(ob, 1)) return 0;
            ob->data[ob->pos++] = (uint8_t)sym;
        } else if (sym == 256) {
            return 1;
        } else {
            int lidx = sym - 257;
            if (lidx < 0 || lidx >= 29) return 0;
            uint32_t lextra = 0;
            if (!BR_ReadBits(br, kLenExtra[lidx], &lextra)) return 0;
            int length = (int)kLenBase[lidx] + (int)lextra;

            int dsym = 0;
            if (!DecodeSymbol(br, dist_tree, &dsym)) return 0;
            if (dsym < 0 || dsym >= 30) return 0;
            uint32_t dextra = 0;
            if (!BR_ReadBits(br, kDistExtra[dsym], &dextra)) return 0;
            size_t dist = (size_t)kDistBase[dsym] + (size_t)dextra;

            if (dist == 0 || dist > ob->pos || !OutBuf_Ensure(ob, (size_t)length)) return 0;
            for (int k = 0; k < length; k++) {
                ob->data[ob->pos] = ob->data[ob->pos - dist];
                ob->pos++;
            }
        }
    }
}

int BO1_ZlibHasValidHeader(const uint8_t* src, size_t src_len) {
    if (!src || src_len < 6) return 0;
    uint8_t cmf = src[0];
    uint8_t flg = src[1];
    if ((cmf & 0x0Fu) != 8u) return 0;               // Apenas método DEFLATE (CM=8)
    if ((cmf >> 4) > 7u) return 0;                   // CINFO máximo RFC 1950 é 7 (janela 32K)
    if ((((uint32_t)cmf * 256u) + flg) % 31u != 0) return 0;
    if (flg & 0x20u) return 0;                       // FDICT não suportado
    return 1;
}

static int ZlibDecompressInternal(const uint8_t* src, size_t src_len,
                                  OutBuf* ob, int exact_trailer_at_end) {
    if (!BO1_ZlibHasValidHeader(src, src_len)) return 0;

    BitReader br;
    br.src = src;
    br.len = exact_trailer_at_end ? (src_len - 4u) : src_len;
    br.byte_pos = 2;
    br.bit_buf = 0;
    br.bit_count = 0;

    uint32_t bfinal = 0;

    do {
        uint32_t btype = 0;
        if (!BR_ReadBits(&br, 1, &bfinal) || !BR_ReadBits(&br, 2, &btype)) return 0;

        if (btype == 0) {
            BR_AlignByte(&br);
            if (br.byte_pos + 4 > br.len) return 0;
            uint16_t len = (uint16_t)br.src[br.byte_pos] | ((uint16_t)br.src[br.byte_pos + 1] << 8);
            uint16_t nlen = (uint16_t)br.src[br.byte_pos + 2] | ((uint16_t)br.src[br.byte_pos + 3] << 8);
            br.byte_pos += 4;
            if ((uint16_t)(~len) != nlen) return 0;
            if (br.byte_pos + len > br.len || !OutBuf_Ensure(ob, len)) return 0;
            memcpy(ob->data + ob->pos, br.src + br.byte_pos, len);
            br.byte_pos += len;
            ob->pos += len;
        } else if (btype == 1) {
            uint8_t lit_lens[MAX_LCODES];
            uint8_t dist_lens[MAX_DCODES];
            for (int i = 0; i <= 143; i++) lit_lens[i] = 8;
            for (int i = 144; i <= 255; i++) lit_lens[i] = 9;
            for (int i = 256; i <= 279; i++) lit_lens[i] = 7;
            for (int i = 280; i <= 287; i++) lit_lens[i] = 8;
            for (int i = 0; i < 32; i++) dist_lens[i] = 5;

            HuffTree lt, dt;
            if (!BuildHuffTree(&lt, lit_lens, 288) || !BuildHuffTree(&dt, dist_lens, 32)) return 0;
            if (!DecodeCodes(&br, &lt, &dt, ob)) return 0;
        } else if (btype == 2) {
            static const uint8_t kCLOrder[19] = {
                16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15
            };
            uint32_t hlit = 0, hdist = 0, hclen = 0;
            if (!BR_ReadBits(&br, 5, &hlit) || !BR_ReadBits(&br, 5, &hdist) || !BR_ReadBits(&br, 4, &hclen)) return 0;
            int nlit = (int)hlit + 257;
            int ndist = (int)hdist + 1;
            int ncl = (int)hclen + 4;
            if (nlit > MAX_LCODES || ndist > MAX_DCODES) return 0;

            uint8_t cl_lens[19];
            memset(cl_lens, 0, sizeof(cl_lens));
            for (int i = 0; i < ncl; i++) {
                uint32_t v = 0;
                if (!BR_ReadBits(&br, 3, &v)) return 0;
                cl_lens[kCLOrder[i]] = (uint8_t)v;
            }
            HuffTree cl_tree;
            if (!BuildHuffTree(&cl_tree, cl_lens, 19)) return 0;

            uint8_t all_lens[MAX_LCODES + MAX_DCODES];
            int idx = 0, total = nlit + ndist;
            while (idx < total) {
                int sym = 0;
                if (!DecodeSymbol(&br, &cl_tree, &sym)) return 0;
                if (sym < 16) {
                    all_lens[idx++] = (uint8_t)sym;
                } else {
                    int rep = 0;
                    uint8_t val = 0;
                    uint32_t extra = 0;
                    if (sym == 16) {
                        if (idx == 0 || !BR_ReadBits(&br, 2, &extra)) return 0;
                        val = all_lens[idx - 1];
                        rep = 3 + (int)extra;
                    } else if (sym == 17) {
                        if (!BR_ReadBits(&br, 3, &extra)) return 0;
                        rep = 3 + (int)extra;
                    } else {
                        if (!BR_ReadBits(&br, 7, &extra)) return 0;
                        rep = 11 + (int)extra;
                    }
                    if (idx + rep > total) return 0;
                    while (rep--) all_lens[idx++] = val;
                }
            }
            HuffTree lt, dt;
            if (!BuildHuffTree(&lt, all_lens, nlit) || !BuildHuffTree(&dt, all_lens + nlit, ndist)) return 0;
            if (!DecodeCodes(&br, &lt, &dt, ob)) return 0;
        } else {
            return 0;
        }
    } while (!bfinal);

    BR_AlignByte(&br);
    size_t trailer_pos = exact_trailer_at_end ? (src_len - 4u) : br.byte_pos;
    if (trailer_pos + 4u > src_len) return 0;

    uint32_t expected_adler = ((uint32_t)src[trailer_pos] << 24) |
                              ((uint32_t)src[trailer_pos + 1] << 16) |
                              ((uint32_t)src[trailer_pos + 2] << 8) |
                              (uint32_t)src[trailer_pos + 3];
    uint32_t actual_adler = BO1_Adler32(ob->data, ob->pos);
    if (expected_adler != actual_adler) return 0;

    return 1;
}

int BO1_ZlibDecompress(const uint8_t* src, size_t src_len,
                       uint8_t* dst, size_t dst_cap, size_t* out_len) {
    if (!src || src_len < 6 || !dst) return 0;
    OutBuf ob;
    ob.data = dst;
    ob.cap = dst_cap;
    ob.max_cap = dst_cap;
    ob.pos = 0;
    ob.owns_buf = 0;

    if (!ZlibDecompressInternal(src, src_len, &ob, 1)) return 0;
    if (out_len) *out_len = ob.pos;
    return 1;
}

int BO1_ZlibDecompressAlloc(const uint8_t* src, size_t src_len,
                            size_t max_out_len,
                            uint8_t** out_buf, size_t* out_len) {
    if (!src || src_len < 6 || max_out_len == 0 || !out_buf) return 0;
    *out_buf = nullptr;
    if (out_len) *out_len = 0;

    size_t init_cap = src_len * 4u;
    if (init_cap < 4096u) init_cap = 4096u;
    if (init_cap > max_out_len) init_cap = max_out_len;

    uint8_t* buf = (uint8_t*)malloc(init_cap);
    if (!buf) return 0;

    OutBuf ob;
    ob.data = buf;
    ob.cap = init_cap;
    ob.max_cap = max_out_len;
    ob.pos = 0;
    ob.owns_buf = 1;

    if (!ZlibDecompressInternal(src, src_len, &ob, 0)) {
        free(ob.data);
        return 0;
    }

    *out_buf = ob.data;
    if (out_len) *out_len = ob.pos;
    return 1;
}
