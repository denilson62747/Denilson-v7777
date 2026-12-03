#include "bo1_entity.h"
#include "bo1_memory.h"
#include "bo1_events.h"
#include "bo1_math.h"
#include "bo1_map_loader.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static gentity_s* s_entities = nullptr;
static gclient_s* s_clients = nullptr;
static int s_entitiesInitialized = 0;
static uint32_t s_totalSpawned = 0;
static uint32_t s_totalFreed = 0;

static const char* AllocArenaString(const char* src) {
    if (!src || !src[0]) return nullptr;
    size_t len = strlen(src) + 1;
    char* dst = (char*)Hunk_AllocLow((int)len, "EntString");
    if (!dst) return nullptr;
    memcpy(dst, src, len);
    return dst;
}

int G_InitEntities(void) {
    if (!g_engineArenaBase) {
        fprintf(stderr, "[BO1 ENTITY] Erro: Hunk Arena nao inicializada antes de G_InitEntities.\n");
        return 0;
    }

    s_entities = (gentity_s*)Hunk_AllocLow((int)(sizeof(gentity_s) * MAX_GENTITIES), "gentities");
    s_clients = (gclient_s*)Hunk_AllocLow((int)(sizeof(gclient_s) * MAX_CLIENTS), "gclients");
    if (!s_entities || !s_clients) {
        fprintf(stderr, "[BO1 ENTITY] Falha ao alocar pool de entidades/clientes no Hunk.\n");
        s_entities = nullptr;
        s_clients = nullptr;
        return 0;
    }

    memset((void*)s_entities, 0, sizeof(gentity_s) * MAX_GENTITIES);
    memset((void*)s_clients, 0, sizeof(gclient_s) * MAX_CLIENTS);

    for (int i = 0; i < MAX_GENTITIES; i++) {
        s_entities[i].number = i;
        s_entities[i].target_ent = ENTITYNUM_NONE;
    }

    // Reservar slot ENTITYNUM_WORLD para geometria do mundo
    s_entities[ENTITYNUM_WORLD].inuse = 1;
    s_entities[ENTITYNUM_WORLD].eType = ET_WORLD_PROP;
    s_entities[ENTITYNUM_WORLD].team = TEAM_NEUTRAL;
    s_entities[ENTITYNUM_WORLD].classname = AllocArenaString("worldspawn");

    s_totalSpawned = 0;
    s_totalFreed = 0;
    s_entitiesInitialized = 1;

    printf("[BO1 ENTITY] Pool de %d entidades (%zu bytes) e %d clientes (%zu bytes) alocados no Hunk.\n",
           MAX_GENTITIES, sizeof(gentity_s) * MAX_GENTITIES,
           MAX_CLIENTS, sizeof(gclient_s) * MAX_CLIENTS);
    return 1;
}

void G_ResetEntitiesForZoneUnload(void) {
    if (!s_entitiesInitialized || !s_entities || !s_clients) return;
    for (int i = 0; i < ENTITYNUM_WORLD; i++) {
        memset((void*)&s_entities[i], 0, sizeof(gentity_s));
        s_entities[i].number = i;
        s_entities[i].target_ent = ENTITYNUM_NONE;
    }
    memset((void*)s_clients, 0, sizeof(gclient_s) * MAX_CLIENTS);
    s_totalSpawned = 0;
    s_totalFreed = 0;
}

void G_ShutdownEntities(void) {
    s_entities = nullptr;
    s_clients = nullptr;
    s_entitiesInitialized = 0;
    printf("[BO1 ENTITY] Subsistema de entidades finalizado.\n");
}

uint32_t G_ValidateArenaReferences(void) {
    if (!s_entitiesInitialized || !s_entities || !s_clients) return 0;
    uint32_t invalid = 0;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!s_clients[i].connected) continue;
        gentity_s* self = s_clients[i].self_ent.get();
        if (!s_clients[i].self_ent.is_valid() || self != &s_entities[i]) {
            invalid++;
        }
    }

    for (int i = 0; i < MAX_GENTITIES; i++) {
        const gentity_s* ent = &s_entities[i];
        if (!ent->inuse) continue;
        if (!ent->classname.is_null() && !ent->classname.is_valid()) invalid++;
        if (!ent->targetname.is_null() && !ent->targetname.is_valid()) invalid++;
        if (!ent->client.is_null()) {
            if (!ent->client.is_valid() || !ArenaPtr_IsPointerInArena((const void*)ent->client.get())) {
                invalid++;
            }
        }
        if (!ent->parent.is_null()) {
            if (!ent->parent.is_valid() || !ArenaPtr_IsPointerInArena((const void*)ent->parent.get())) {
                invalid++;
            }
        }
    }
    return invalid;
}

gentity_s* G_Spawn(BO1EntityType type, const char* classname, const char* targetname) {
    if (!s_entitiesInitialized || !s_entities) return nullptr;

    // Slots 0..(MAX_CLIENTS-1) são reservados para jogadores; slots >= MAX_CLIENTS para entidades de mundo/IA
    int start_idx = (type == ET_PLAYER) ? 0 : MAX_CLIENTS;
    int end_idx = (type == ET_PLAYER) ? MAX_CLIENTS : ENTITYNUM_WORLD;

    for (int i = start_idx; i < end_idx; i++) {
        if (!s_entities[i].inuse) {
            gentity_s* ent = &s_entities[i];
            memset((void*)ent, 0, sizeof(gentity_s));
            ent->number = i;
            ent->eType = (uint32_t)type;
            ent->inuse = 1;
            ent->target_ent = ENTITYNUM_NONE;
            ent->team = (type == ET_PLAYER) ? TEAM_ALLIES :
                        (type == ET_ZOMBIE) ? TEAM_ZOMBIES : TEAM_NEUTRAL;
            ent->classname = AllocArenaString(classname ? classname : "entity_generic");
            ent->targetname = AllocArenaString(targetname);
            ent->mins[0] = -15.0f; ent->mins[1] = -15.0f; ent->mins[2] = 0.0f;
            ent->maxs[0] =  15.0f; ent->maxs[1] =  15.0f; ent->maxs[2] = 72.0f;

            s_totalSpawned++;
            Evt_Emit(EVT_ENTITY_SPAWNED, ent->number, ENTITYNUM_NONE, (int32_t)type, ent->zone_id, 0.0f, classname);
            return ent;
        }
    }

    fprintf(stderr, "[BO1 ENTITY] Aviso: Limite de entidades atingido (%d).\n", MAX_GENTITIES);
    return nullptr;
}

void G_FreeEntity(gentity_s* ent) {
    if (!s_entitiesInitialized || !ent || ent->number == ENTITYNUM_WORLD) return;
    if (ent->inuse) {
        int32_t num = ent->number;
        memset((void*)ent, 0, sizeof(gentity_s));
        ent->number = num;
        ent->target_ent = ENTITYNUM_NONE;
        s_totalFreed++;
    }
}

gentity_s* G_GetEntity(int ent_num) {
    if (!s_entitiesInitialized || ent_num < 0 || ent_num >= MAX_GENTITIES) return nullptr;
    return &s_entities[ent_num];
}

gclient_s* G_GetClient(int client_num) {
    if (!s_entitiesInitialized || client_num < 0 || client_num >= MAX_CLIENTS) return nullptr;
    return &s_clients[client_num];
}

gentity_s* G_BindPlayerClient(int client_num, const float spawn_origin[3]) {
    if (!s_entitiesInitialized || client_num < 0 || client_num >= MAX_CLIENTS) return nullptr;

    gentity_s* ent = &s_entities[client_num];
    gclient_s* cl = &s_clients[client_num];

    memset((void*)ent, 0, sizeof(gentity_s));
    memset((void*)cl, 0, sizeof(gclient_s));

    ent->number = client_num;
    ent->eType = ET_PLAYER;
    ent->flags = ENT_FLAG_SOLID | ENT_FLAG_TAKEDAMAGE | ENT_FLAG_ACTIVE_ZONE;
    ent->inuse = 1;
    ent->health = 100;
    ent->max_health = 100;
    ent->team = TEAM_ALLIES;
    ent->zone_id = 0;
    ent->target_ent = ENTITYNUM_NONE;
    ent->classname = AllocArenaString("player");
    ent->client = cl; // Armazenado como offset uint32_t via ArenaPtr<gclient_s>

    ent->mins[0] = -15.0f; ent->mins[1] = -15.0f; ent->mins[2] = 0.0f;
    ent->maxs[0] =  15.0f; ent->maxs[1] =  15.0f; ent->maxs[2] = 72.0f;

    if (spawn_origin) {
        VectorCopy(spawn_origin, ent->origin);
        VectorCopy(spawn_origin, cl->ps.origin);
    }

    cl->connected = 1;
    cl->score = 500;       // Pontuação inicial clássica
    cl->total_score = 500;
    cl->self_ent = ent;    // Referência circular validada via ArenaPtr<gentity_s>
    cl->ps.gravity = 800;
    cl->ps.speed = 190.0f;

    s_totalSpawned++;
    Evt_Emit(EVT_ENTITY_SPAWNED, ent->number, ENTITYNUM_NONE, ET_PLAYER, 0, 0.0f, "player");
    return ent;
}

gentity_s* G_FindByTargetname(const char* targetname) {
    if (!s_entitiesInitialized || !targetname || !targetname[0]) return nullptr;
    for (int i = 0; i < ENTITYNUM_WORLD; i++) {
        if (s_entities[i].inuse && s_entities[i].targetname != nullptr) {
            if (strcmp(s_entities[i].targetname.get(), targetname) == 0) {
                return &s_entities[i];
            }
        }
    }
    return nullptr;
}

gentity_s* G_FindNearestByType(BO1EntityType type, const float origin[3], float max_dist) {
    if (!s_entitiesInitialized || !origin) return nullptr;
    gentity_s* best = nullptr;
    float best_sq = max_dist * max_dist;
    for (int i = 0; i < ENTITYNUM_WORLD; i++) {
        if (!s_entities[i].inuse || s_entities[i].eType != (uint32_t)type) continue;
        float dx = s_entities[i].origin[0] - origin[0];
        float dy = s_entities[i].origin[1] - origin[1];
        float dz = s_entities[i].origin[2] - origin[2];
        float dsq = dx * dx + dy * dy + dz * dz;
        if (dsq <= best_sq) {
            best_sq = dsq;
            best = &s_entities[i];
        }
    }
    return best;
}

void G_SetBounds(gentity_s* ent, const float mins[3], const float maxs[3]) {
    if (!ent || !mins || !maxs) return;
    VectorCopy(mins, ent->mins);
    VectorCopy(maxs, ent->maxs);
}

static int RayIntersectsAABB(const float ro[3], const float rd[3],
                             const float bmin[3], const float bmax[3],
                             float max_dist, float* out_t, float out_normal[3]) {
    float tmin = 0.0f;
    float tmax = max_dist;
    int hit_axis = -1;
    float hit_sign = 0.0f;

    for (int axis = 0; axis < 3; axis++) {
        if (fabsf(rd[axis]) < 1e-6f) {
            if (ro[axis] < bmin[axis] || ro[axis] > bmax[axis]) return 0;
        } else {
            float invD = 1.0f / rd[axis];
            float t1 = (bmin[axis] - ro[axis]) * invD;
            float t2 = (bmax[axis] - ro[axis]) * invD;
            float sign = -1.0f;
            if (t1 > t2) {
                float tmp = t1; t1 = t2; t2 = tmp;
                sign = 1.0f;
            }
            if (t1 > tmin) {
                tmin = t1;
                hit_axis = axis;
                hit_sign = sign;
            }
            if (t2 < tmax) {
                tmax = t2;
            }
            if (tmin > tmax) return 0;
        }
    }

    if (tmin < 0.0f || tmin > max_dist) return 0;
    *out_t = tmin;
    if (out_normal) {
        out_normal[0] = out_normal[1] = out_normal[2] = 0.0f;
        if (hit_axis >= 0) out_normal[hit_axis] = hit_sign;
        else out_normal[1] = 1.0f;
    }
    return 1;
}

int G_TraceEntities(const float start[3], const float dir[3], float max_dist, int ignore_ent, BO1TraceResult* out_trace) {
    if (!out_trace) return 0;
    memset(out_trace, 0, sizeof(BO1TraceResult));
    out_trace->entity_num = ENTITYNUM_NONE;
    out_trace->fraction = 1.0f;

    if (!s_entitiesInitialized || !start || !dir || max_dist <= 0.0f) return 0;

    vec3_t ndir;
    VectorCopy(dir, ndir);
    if (VectorNormalize(ndir) < 1e-6f) return 0;

    float closest_t = max_dist;
    for (int i = 0; i < ENTITYNUM_WORLD; i++) {
        gentity_s* ent = &s_entities[i];
        if (!ent->inuse || i == ignore_ent) continue;
        if ((ent->flags & ENT_FLAG_DEAD) || !(ent->flags & ENT_FLAG_SOLID)) continue;

        float bmin[3] = {
            ent->origin[0] + ent->mins[0],
            ent->origin[1] + ent->mins[1],
            ent->origin[2] + ent->mins[2]
        };
        float bmax[3] = {
            ent->origin[0] + ent->maxs[0],
            ent->origin[1] + ent->maxs[1],
            ent->origin[2] + ent->maxs[2]
        };

        float t = 0.0f;
        float normal[3] = {0.0f, 0.0f, 0.0f};
        if (RayIntersectsAABB(start, ndir, bmin, bmax, closest_t, &t, normal)) {
            closest_t = t;
            out_trace->hit = 1;
            out_trace->entity_num = i;
            out_trace->fraction = t / max_dist;
            out_trace->hit_pos[0] = start[0] + ndir[0] * t;
            out_trace->hit_pos[1] = start[1] + ndir[1] * t;
            out_trace->hit_pos[2] = start[2] + ndir[2] * t;
            VectorCopy(normal, out_trace->hit_normal);
        }
    }

    return out_trace->hit;
}

int G_Damage(gentity_s* target, gentity_s* attacker, int damage, int hit_zone) {
    if (!s_entitiesInitialized || !target || !target->inuse || damage <= 0) return 0;
    if (!(target->flags & ENT_FLAG_TAKEDAMAGE) || (target->flags & ENT_FLAG_DEAD)) return 0;

    int final_damage = damage;
    if (hit_zone == 1) {
        final_damage = (damage * 3) / 2; // Bônus de dano em região crítica
    }

    target->health -= final_damage;
    int attacker_num = attacker ? attacker->number : ENTITYNUM_NONE;

    Evt_Emit(EVT_ENTITY_DAMAGED, target->number, attacker_num, final_damage, hit_zone, (float)target->health,
             target->classname ? target->classname.get() : "entity");

    if (target->health <= 0) {
        target->health = 0;
        target->flags |= ENT_FLAG_DEAD;
        target->flags &= ~ENT_FLAG_SOLID;

        if (attacker && attacker->client != nullptr) {
            gclient_s* cl = attacker->client.get();
            if (target->eType == ET_ZOMBIE) {
                cl->kills++;
                if (hit_zone == 1) cl->headshots++;
                int pts = (hit_zone == 1) ? 100 : 60;
                cl->score += pts;
                cl->total_score += pts;
            }
        }

        if (target->eType == ET_PLAYER) {
            if (target->client != nullptr) {
                target->client->downs++;
            }
            Evt_Emit(EVT_PLAYER_DOWNED, target->number, attacker_num, 0, 0, 0.0f, "player_downed");
        }

        Evt_Emit(EVT_ENTITY_KILLED, target->number, attacker_num, (int32_t)target->eType, hit_zone, 0.0f,
                 target->classname ? target->classname.get() : "entity");
        return 2; // Morreu
    }

    if (attacker && attacker->client != nullptr && target->eType == ET_ZOMBIE) {
        attacker->client->score += 10;
        attacker->client->total_score += 10;
    }

    return 1; // Dano aplicado
}

void G_RunEntities(float delta_time, int server_time_ms) {
    if (!s_entitiesInitialized || delta_time <= 0.0f) return;

    for (int i = 0; i < ENTITYNUM_WORLD; i++) {
        gentity_s* ent = &s_entities[i];
        if (!ent->inuse) continue;

        if (ent->eType == ET_PLAYER) {
            CM_ResolvePlayerMovement(ent->origin, 15.0f, 72.0f, ent->velocity, delta_time);
        } else if (ent->eType == ET_ZOMBIE && !(ent->flags & ENT_FLAG_DEAD)) {
            if (CM_ResolvePlayerMovement(ent->origin, 16.0f, 72.0f, ent->velocity, delta_time)) {
                // Desvio tangencial leve ao contornar pilares ou paredes
                float side[3] = { -ent->velocity[1] * 0.6f, ent->velocity[0] * 0.6f, 0.0f };
                CM_ResolvePlayerMovement(ent->origin, 16.0f, 72.0f, side, delta_time);
            }
        } else {
            ent->origin[0] += ent->velocity[0] * delta_time;
            ent->origin[1] += ent->velocity[1] * delta_time;
            ent->origin[2] += ent->velocity[2] * delta_time;
        }

        if (ent->eType == ET_PLAYER && ent->client != nullptr) {
            gclient_s* cl = ent->client.get();
            VectorCopy(ent->origin, cl->ps.origin);
            VectorCopy(ent->velocity, cl->ps.velocity);
            cl->ps.commandTime = server_time_ms;
        }
    }
}

BO1EntityStats G_GetEntityStats(void) {
    BO1EntityStats st;
    memset(&st, 0, sizeof(st));
    st.total_spawned = s_totalSpawned;
    st.total_freed = s_totalFreed;

    if (!s_entitiesInitialized) return st;

    for (int i = 0; i < ENTITYNUM_WORLD; i++) {
        if (!s_entities[i].inuse) continue;
        st.active_count++;
        switch (s_entities[i].eType) {
            case ET_PLAYER: st.player_count++; break;
            case ET_ZOMBIE:
                if (!(s_entities[i].flags & ENT_FLAG_DEAD)) st.zombie_count++;
                break;
            case ET_DOOR_TRIGGER:
            case ET_WEAPON_PICKUP:
            case ET_PERK_MACHINE:
            case ET_BARRICADE:
                st.interactive_count++;
                break;
            default: break;
        }
    }
    return st;
}
