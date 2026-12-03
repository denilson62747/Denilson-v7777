#pragma once

#include "bo1_types.h"
#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Independent 3D Demo Map & Procedural Generator
// Ambiente de testes 100% independente, sem assets proprietários da Activision
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float x, y, z;
} DemoVector3;

typedef struct {
    DemoVector3 position;
    DemoVector3 forward;
    DemoVector3 right;
    float yaw;
    float pitch;
    float move_speed;
} FirstPersonCamera;

typedef struct {
    DemoVector3 min_bounds;
    DemoVector3 max_bounds;
    int is_solid;
} DemoBoxCollider;

// Inicialização do Ambiente Independente
int  DemoWorld_Init(void);
void DemoWorld_Update(float delta_time, const usercmd_s* cmd);
void DemoWorld_Shutdown(void);

// Câmera e Física
FirstPersonCamera* DemoWorld_GetCamera(void);
int DemoWorld_CheckCollision(DemoVector3 new_pos, float radius);

// Geração de FastFile Sintético Completo para o Mapa Demo
int DemoWorld_GenerateDemoFastFile(const char* filepath);

#ifdef __cplusplus
}
#endif
