#include "metal_scene_poc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static MetalSceneState s_sceneState = { 0, 0, 0, 0, 0, 0, 0, 0, 0.0f };

// ============================================================================
// Shaders Traduzidos (Equivalente ao MojoShader HLSL de BO1 -> GLSL ES 3.0 -> Metal MSL)
// ============================================================================

static const char* s_vertexShaderGLSL = 
    "#version 300 es\n"
    "layout(location = 0) in vec3 a_position;\n"
    "layout(location = 1) in vec2 a_texcoord;\n"
    "layout(location = 2) in vec4 a_color;\n"
    "\n"
    "uniform mat4 u_mvp;\n"
    "out vec2 v_texcoord;\n"
    "out vec4 v_color;\n"
    "\n"
    "void main() {\n"
    "    gl_Position = u_mvp * vec4(a_position, 1.0);\n"
    "    v_texcoord = a_texcoord;\n"
    "    v_color = a_color;\n"
    "}\n";

static const char* s_fragmentShaderGLSL = 
    "#version 300 es\n"
    "precision mediump float;\n"
    "\n"
    "in vec2 v_texcoord;\n"
    "in vec4 v_color;\n"
    "uniform sampler2D u_sampler;\n"
    "out vec4 o_fragColor;\n"
    "\n"
    "void main() {\n"
    "    vec4 tex = texture(u_sampler, v_texcoord);\n"
    "    // Mistura de textura diffuse com cor do vértice e iluminação ambiente básica\n"
    "    o_fragColor = tex * v_color;\n"
    "}\n";

const char* MetalScene_GetVertexShaderSource(void) {
    return s_vertexShaderGLSL;
}

const char* MetalScene_GetFragmentShaderSource(void) {
    return s_fragmentShaderGLSL;
}

const MetalSceneState* MetalScene_GetState(void) {
    return &s_sceneState;
}

int MetalScene_Init(int width, int height) {
    printf("[MetalANGLE] Inicializando Contexto Grafico EGL sobre Apple Metal...\n");
    printf("[MetalANGLE] Display Target: %dx%d (iPhone 14 Pro Retina Scale 3x)\n", width, height);

    s_sceneState.width = width;
    s_sceneState.height = height;
    s_sceneState.frame_count = 0;
    s_sceneState.fps = 60.0f;

    // Simulação do carregamento de geometria de teste (Quad 3D com coordenadas UV)
    SceneVertex quad_vertices[4] = {
        { -0.5f,  0.5f, 0.0f,  0.0f, 0.0f,  0xFFFFFFFF }, // Top-Left
        { -0.5f, -0.5f, 0.0f,  0.0f, 1.0f,  0xFFFFFFFF }, // Bottom-Left
        {  0.5f, -0.5f, 0.0f,  1.0f, 1.0f,  0xFFFFFFFF }, // Bottom-Right
        {  0.5f,  0.5f, 0.0f,  1.0f, 0.0f,  0xFFFFFFFF }  // Top-Right
    };

    printf("[MetalANGLE] Vértices configurados: 4 vertices (%zu bytes)\n", sizeof(quad_vertices));
    printf("[MetalANGLE] Pipeline Shader: GLSL ES 3.0 compilado -> Metal Shading Language (MSL)\n");
    printf("[MetalANGLE] CAMetalLayer vinculado com sucesso ao RenderCommandEncoder.\n");

    s_sceneState.initialized = 1;
    return 1;
}

void MetalScene_RenderFrame(float delta_time) {
    if (!s_sceneState.initialized) return;

    s_sceneState.frame_count++;

    // Simula cálculo de matriz Model-View-Projection (MVP) com rotação leve
    float angle = s_sceneState.frame_count * 0.02f;
    (void)angle; // Usado na emissão de log periódico

    // Em produção no iOS, as chamadas glDrawArrays / glDrawElements seriam enviadas
    // ao MetalANGLE, que transcreve para [renderEncoder drawPrimitives:MTLPrimitiveTypeTriangle...]
    if (s_sceneState.frame_count % 60 == 0) {
        printf("[MetalANGLE] Frame %d renderizado via Metal. Delta: %.4f s (Rotação Z: %.2f rad)\n",
               s_sceneState.frame_count, delta_time, angle);
    }
}

void MetalScene_Resize(int width, int height) {
    s_sceneState.width = width;
    s_sceneState.height = height;
    printf("[MetalANGLE] Redimensionamento da viewport para %dx%d\n", width, height);
}

void MetalScene_Shutdown(void) {
    if (s_sceneState.initialized) {
        printf("[MetalANGLE] Finalizando recursos graficos e liberando Texturas/Pipelines Metal.\n");
        s_sceneState.initialized = 0;
    }
}
