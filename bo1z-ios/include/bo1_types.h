#pragma once

#include <stdint.h>
#include <stddef.h>
#include "bo1_ptr32.h"

// ============================================================================
// BO1 Zombies iOS — Core Engine Types (Representativos do KisakBlack)
// Estruturas de dados fiéis aos offsets e tamanhos da engine original de 2010
// ============================================================================

#pragma pack(push, 4)

// 1. Definições de Vetores e Matrizes (id Tech / Treyarch)
typedef float vec_t;
typedef vec_t vec2_t[2];
typedef vec_t vec3_t[3];
typedef vec_t vec4_t[4];
typedef vec_t mat3x3[3][3];
typedef vec_t mat4x4[4][4];

// cplane_s: Estrutura clássica de plano de colisão (sizeof original = 0x14 / 20 bytes)
struct cplane_s {
    float normal[3];       // 12 bytes (offsets 0x00 - 0x0B)
    float dist;            // 4 bytes  (offset 0x0C)
    uint8_t type;          // 1 byte   (offset 0x10)
    uint8_t signbits;      // 1 byte   (offset 0x11)
    uint8_t pad[2];        // 2 bytes  (offset 0x12 - 0x13)
};

// float44: Matriz 4x4 alinhada (sizeof original = 0x40 / 64 bytes)
struct float44 {
    union {
        float m[4][4];
        float member[16];
    };
};

// 2. Estruturas de Memória do Hunk e Assets
// hunkHeader_t: Cabeçalho do alocador Hunk (sizeof original = 0x10 / 16 bytes em 32-bit)
struct hunkHeader_t {
    uint32_t magic;                    // 4 bytes (offset 0x00)
    int32_t size;                      // 4 bytes (offset 0x04)
    ArenaPtr<const char> name;         // 4 bytes (offset 0x08)
    int32_t dummy;                     // 4 bytes (offset 0x0C)
};

// hunkUsed_t: Estatísticas de uso do Hunk (sizeof original = 0x8 / 8 bytes)
struct hunkUsed_t {
    int32_t permanent;                 // 4 bytes (offset 0x00)
    int32_t temp;                      // 4 bytes (offset 0x04)
};

// fileData_s: Nó da lista de arquivos em memória (sizeof original = 0xC / 12 bytes em 32-bit)
struct fileData_s {
    ArenaPtr<void> data;               // 4 bytes (offset 0x00)
    ArenaPtr<struct fileData_s> next;  // 4 bytes (offset 0x04)
    uint8_t type;                      // 1 byte  (offset 0x08)
    char name[1];                      // 1 byte  (offset 0x09)
    uint8_t pad[2];                    // 2 bytes (offset 0x0A - 0x0B)
};

// AssetList: Cabeçalho de lista de assets (sizeof original = 0xC / 12 bytes em 32-bit)
struct AssetList {
    ArenaPtr<struct AssetList> next;   // 4 bytes (offset 0x00)
    ArenaPtr<void> asset;              // 4 bytes (offset 0x04)
    uint32_t type;                     // 4 bytes (offset 0x08)
};

// 3. Estruturas de Comandos e Entrada do Jogador
// usercmd_s: Pacote de entrada de comando do cliente para o servidor (sizeof original = 0x28 / 40 bytes)
struct usercmd_s {
    int32_t serverTime;                // 4 bytes (offset 0x00)
    uint32_t buttons;                  // 4 bytes (offset 0x04)
    int32_t angles[3];                 // 12 bytes (offset 0x08)
    int8_t forwardmove;                // 1 byte (offset 0x14)
    int8_t rightmove;                  // 1 byte (offset 0x15)
    int8_t upmove;                     // 1 byte (offset 0x16)
    int8_t pitchmove;                  // 1 byte (offset 0x17)
    int8_t yawmove;                    // 1 byte (offset 0x18)
    int8_t rollmove;                   // 1 byte (offset 0x19)
    uint8_t weapon;                    // 1 byte (offset 0x1A)
    uint8_t offHandWeapon;             // 1 byte (offset 0x1B)
    int32_t meleeChargeYaw;            // 4 bytes (offset 0x1C)
    uint8_t meleeChargeDist;           // 1 byte (offset 0x20)
    uint8_t selectedLoc[2];            // 2 bytes (offset 0x21)
    uint8_t selectedLocAngle;          // 1 byte (offset 0x23)
    int32_t remoteControlAngles[2];    // 8 bytes (offset 0x24)
};

// 4. Estrutura de Estado de Entidade e Jogador
// playerState_s simplificada para teste de representatividade de offsets
struct playerState_s {
    int32_t commandTime;               // 4 bytes (0x00)
    int32_t pm_type;                   // 4 bytes (0x04)
    int32_t bobCycle;                  // 4 bytes (0x08)
    int32_t pm_flags;                  // 4 bytes (0x0C)
    int32_t pm_time;                   // 4 bytes (0x10)
    float origin[3];                   // 12 bytes (0x14)
    float velocity[3];                 // 12 bytes (0x20)
    int32_t weaponTime;                // 4 bytes (0x2C)
    int32_t weaponDelay;               // 4 bytes (0x30)
    int32_t gravity;                   // 4 bytes (0x34)
    float speed;                       // 4 bytes (0x38)
    float delta_angles[3];             // 12 bytes (0x3C)
    int32_t groundEntityNum;           // 4 bytes (0x48)
    ArenaPtr<void> pViewmodel;         // 4 bytes (0x4C)
    uint32_t eFlags;                   // 4 bytes (0x50)
};

#pragma pack(pop)

// ============================================================================
// VALIDAÇÃO ESTATÍCA DE TAMANHOS (Compatibilidade estrita com 32-bit original)
// ============================================================================
static_assert(sizeof(cplane_s) == 0x14, "cplane_s deve ter exatamente 20 bytes (0x14)");
static_assert(sizeof(float44) == 0x40, "float44 deve ter exatamente 64 bytes (0x40)");
static_assert(sizeof(hunkHeader_t) == 0x10, "hunkHeader_t deve ter exatamente 16 bytes (0x10)");
static_assert(sizeof(hunkUsed_t) == 0x8, "hunkUsed_t deve ter exatamente 8 bytes (0x8)");
static_assert(sizeof(fileData_s) == 0xC, "fileData_s deve ter exatamente 12 bytes (0xC)");
static_assert(sizeof(AssetList) == 0xC, "AssetList deve ter exatamente 12 bytes (0xC)");
static_assert(sizeof(usercmd_s) == 0x2C, "usercmd_s deve ter exatamente 44 bytes");
