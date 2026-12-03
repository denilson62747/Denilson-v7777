#pragma once

#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — MetalANGLE Minimal Graphics Scene Architecture
// Interface que conecta o renderizador OpenGL ES 3.0 / MojoShader ao Metal no iOS
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float x, y, z;       // Posição no espaço 3D (12 bytes)
    float u, v;          // Coordenadas UV de textura (8 bytes)
    uint32_t color;      // Cor empacotada RGBA (4 bytes)
} SceneVertex;

typedef struct {
    int initialized;
    int width;
    int height;
    uint32_t vao;
    uint32_t vbo;
    uint32_t program;
    uint32_t texture;
    int frame_count;
    float fps;
} MetalSceneState;

// Ciclo de vida da cena MetalANGLE
int  MetalScene_Init(int width, int height);
void MetalScene_RenderFrame(float delta_time);
void MetalScene_Resize(int width, int height);
void MetalScene_Shutdown(void);
const MetalSceneState* MetalScene_GetState(void);

// Obtenção dos fontes de shader traduzidos (MojoShader HLSL -> GLSL ES 3.0 -> Metal)
const char* MetalScene_GetVertexShaderSource(void);
const char* MetalScene_GetFragmentShaderSource(void);

#ifdef __cplusplus
}
#endif
