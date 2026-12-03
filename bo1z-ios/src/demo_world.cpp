#include "demo_world.h"
#include "bo1_fastfile.h"
#include "bo1_memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static FirstPersonCamera s_camera;
static DemoBoxCollider s_obstacles[16];
static int s_numObstacles = 0;
static int s_worldInitialized = 0;

int DemoWorld_Init(void) {
    memset(&s_camera, 0, sizeof(s_camera));
    s_camera.position = { 0.0f, 0.0f, 40.0f }; // Altura de olho do jogador
    s_camera.yaw = 0.0f;
    s_camera.pitch = 0.0f;
    s_camera.move_speed = 250.0f; // unidades por segundo

    // Criar barreiras e paredes do mapa de sobrevivência independente ("Bunker 51")
    s_numObstacles = 0;
    
    // Paredes do perímetro (Bunker 1000x1000 unidades)
    s_obstacles[s_numObstacles++] = { { -500.0f, -500.0f, 0.0f }, { -500.0f, 500.0f, 200.0f }, 1 };
    s_obstacles[s_numObstacles++] = { { -500.0f, 500.0f, 0.0f }, { 500.0f, 500.0f, 200.0f }, 1 };
    s_obstacles[s_numObstacles++] = { { 500.0f, -500.0f, 0.0f }, { 500.0f, 500.0f, 200.0f }, 1 };
    s_obstacles[s_numObstacles++] = { { -500.0f, -500.0f, 0.0f }, { 500.0f, -500.0f, 200.0f }, 1 };

    // Obstáculos centrais (pilares e barricadas)
    s_obstacles[s_numObstacles++] = { { -150.0f, -150.0f, 0.0f }, { -100.0f, -100.0f, 150.0f }, 1 };
    s_obstacles[s_numObstacles++] = { { 100.0f, 100.0f, 0.0f }, { 150.0f, 150.0f, 150.0f }, 1 };
    s_obstacles[s_numObstacles++] = { { -150.0f, 100.0f, 0.0f }, { -100.0f, 150.0f, 150.0f }, 1 };
    s_obstacles[s_numObstacles++] = { { 100.0f, -150.0f, 0.0f }, { 150.0f, -100.0f, 150.0f }, 1 };

    s_worldInitialized = 1;
    printf("[DEMO WORLD] Ambiente 3D independente \"Bunker 51\" inicializado com sucesso.\n");
    return 1;
}

int DemoWorld_CheckCollision(DemoVector3 new_pos, float radius) {
    for (int i = 0; i < s_numObstacles; i++) {
        const DemoBoxCollider& obs = s_obstacles[i];
        if (!obs.is_solid) continue;

        // Verificar colisão AABB simplificada com raio do jogador
        if (new_pos.x + radius > obs.min_bounds.x && new_pos.x - radius < obs.max_bounds.x &&
            new_pos.y + radius > obs.min_bounds.y && new_pos.y - radius < obs.max_bounds.y) {
            return 1; // Colisão detectada
        }
    }
    return 0; // Sem colisão
}

void DemoWorld_Update(float delta_time, const usercmd_s* cmd) {
    if (!s_worldInitialized) return;

    // Calcular vetores Forward e Right baseados no Yaw da câmera
    float rad_yaw = s_camera.yaw * (float)(3.14159265358979323846 / 180.0);
    s_camera.forward = { cosf(rad_yaw), sinf(rad_yaw), 0.0f };
    s_camera.right = { -sinf(rad_yaw), cosf(rad_yaw), 0.0f };

    DemoVector3 velocity = { 0.0f, 0.0f, 0.0f };

    if (cmd) {
        // Converter comandos de movimento do usercmd_s para o mundo 3D
        if (cmd->forwardmove > 0) {
            velocity.x += s_camera.forward.x * s_camera.move_speed;
            velocity.y += s_camera.forward.y * s_camera.move_speed;
        } else if (cmd->forwardmove < 0) {
            velocity.x -= s_camera.forward.x * s_camera.move_speed;
            velocity.y -= s_camera.forward.y * s_camera.move_speed;
        }

        if (cmd->rightmove > 0) {
            velocity.x += s_camera.right.x * s_camera.move_speed;
            velocity.y += s_camera.right.y * s_camera.move_speed;
        } else if (cmd->rightmove < 0) {
            velocity.x -= s_camera.right.x * s_camera.move_speed;
            velocity.y -= s_camera.right.y * s_camera.move_speed;
        }

        // Simular rotação de câmera baseada em deltas de ângulo
        if (cmd->angles[1] != 0) {
            s_camera.yaw += (float)cmd->angles[1] * 0.001f;
        }
    }

    // Aplicar movimento com verificação de colisão nos eixos X e Y separadamente (slide)
    DemoVector3 next_pos_x = s_camera.position;
    next_pos_x.x += velocity.x * delta_time;
    if (!DemoWorld_CheckCollision(next_pos_x, 20.0f)) {
        s_camera.position.x = next_pos_x.x;
    }

    DemoVector3 next_pos_y = s_camera.position;
    next_pos_y.y += velocity.y * delta_time;
    if (!DemoWorld_CheckCollision(next_pos_y, 20.0f)) {
        s_camera.position.y = next_pos_y.y;
    }
}

FirstPersonCamera* DemoWorld_GetCamera(void) {
    return &s_camera;
}

void DemoWorld_Shutdown(void) {
    s_worldInitialized = 0;
    printf("[DEMO WORLD] Ambiente 3D encerrado.\n");
}

int DemoWorld_GenerateDemoFastFile(const char* filepath) {
    if (!filepath) return 0;

    FILE* fp = fopen(filepath, "wb");
    if (!fp) return 0;

    // Gerar FastFile sintético contendo ativos do mapa independente
    const char* demo_assets[][3] = {
        { "rawfile", "maps/bunker51.gsc", "main() { level.zone_name = \"bunker51\"; level.zombie_health = 100; }" },
        { "material", "material/mtl_concrete_bunker", "shader: metal_pbr; diffuse: concrete_d.tga; normal: concrete_n.tga" },
        { "image", "texture/concrete_d", "PROCEDURAL_GRUNGE_CONCRETE_RGB_DATA" },
        { "stringtable", "stringtables/bunker_ui.csv", "id,text\n1,Survive the Horde\n2,Barricade Rebuilt\n3,Mystery Chest" }
    };
    uint32_t num_assets = 4;

    uint32_t payload_size = 0;
    for (uint32_t i = 0; i < num_assets; i++) {
        payload_size += sizeof(uint32_t) + 64 + sizeof(uint32_t) + (uint32_t)strlen(demo_assets[i][2]) + 1;
    }

    FastFileHeader header;
    header.magic = FASTFILE_MAGIC;
    header.version = FASTFILE_VERSION;
    header.flags = 0;
    header.asset_count = num_assets;
    header.compressed_size = payload_size;
    header.uncompressed_size = payload_size;

    fwrite(&header, sizeof(header), 1, fp);

    for (uint32_t i = 0; i < num_assets; i++) {
        uint32_t type = ASSET_TYPE_RAWFILE;
        if (strcmp(demo_assets[i][0], "material") == 0) type = ASSET_TYPE_MATERIAL;
        else if (strcmp(demo_assets[i][0], "image") == 0) type = ASSET_TYPE_IMAGE;
        else if (strcmp(demo_assets[i][0], "stringtable") == 0) type = ASSET_TYPE_STRINGTABLE;

        fwrite(&type, sizeof(uint32_t), 1, fp);

        char name_buf[64];
        memset(name_buf, 0, sizeof(name_buf));
        strncpy(name_buf, demo_assets[i][1], 63);
        fwrite(name_buf, 64, 1, fp);

        uint32_t psize = (uint32_t)strlen(demo_assets[i][2]) + 1;
        fwrite(&psize, sizeof(uint32_t), 1, fp);
        fwrite(demo_assets[i][2], psize, 1, fp);
    }

    fclose(fp);
    printf("[DEMO WORLD] FastFile sintetico do mapa gerado em \"%s\" (%u assets).\n", filepath, num_assets);
    return 1;
}
