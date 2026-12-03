#include "bo1_events.h"
#include "bo1_cmd.h"
#include "bo1_entity.h"
#include "bo1_gamestate.h"
#include "bo1_zones.h"
#include "bo1_spawner.h"
#include "bo1_assets.h"
#include "bo1_player_weapons.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int active;
    BO1EventType filter_type;
    BO1EventCallback callback;
    void* user_data;
} EventSubscriber;

static BO1Event s_queue[MAX_EVENT_QUEUE];
static uint32_t s_head = 0;
static uint32_t s_tail = 0;
static uint32_t s_pending = 0;
static uint32_t s_nextSeq = 1;
static uint32_t s_totalDispatched = 0;
static EventSubscriber s_subs[MAX_EVENT_SUBS];
static int s_evtInitialized = 0;

const char* Evt_TypeName(BO1EventType type) {
    switch (type) {
        case EVT_GAME_STATE_CHANGED: return "GAME_STATE_CHANGED";
        case EVT_ZONE_UNLOCKED:      return "ZONE_UNLOCKED";
        case EVT_DOOR_OPENED:        return "DOOR_OPENED";
        case EVT_ENTITY_SPAWNED:     return "ENTITY_SPAWNED";
        case EVT_ENTITY_DAMAGED:     return "ENTITY_DAMAGED";
        case EVT_ENTITY_KILLED:      return "ENTITY_KILLED";
        case EVT_WEAPON_FIRED:       return "WEAPON_FIRED";
        case EVT_WEAPON_RELOADED:    return "WEAPON_RELOADED";
        case EVT_ROUND_STARTED:      return "ROUND_STARTED";
        case EVT_ROUND_ENDED:        return "ROUND_ENDED";
        case EVT_ASSET_MISSING:      return "ASSET_MISSING";
        case EVT_PLAYER_DOWNED:      return "PLAYER_DOWNED";
        default:                     return "NONE";
    }
}

void Evt_Init(void) {
    memset(s_queue, 0, sizeof(s_queue));
    memset(s_subs, 0, sizeof(s_subs));
    s_head = 0;
    s_tail = 0;
    s_pending = 0;
    s_nextSeq = 1;
    s_totalDispatched = 0;
    s_evtInitialized = 1;
    printf("[BO1 EVENTS] Barramento de eventos inicializado (Fila: %d slots).\n", MAX_EVENT_QUEUE);
}

void Evt_Shutdown(void) {
    s_pending = 0;
    s_evtInitialized = 0;
    printf("[BO1 EVENTS] Barramento de eventos encerrado (Total despachado: %u).\n", s_totalDispatched);
}

int Evt_Subscribe(BO1EventType filter_type, BO1EventCallback cb, void* user_data) {
    if (!s_evtInitialized || !cb) return -1;
    for (int i = 0; i < MAX_EVENT_SUBS; i++) {
        if (!s_subs[i].active) {
            s_subs[i].active = 1;
            s_subs[i].filter_type = filter_type;
            s_subs[i].callback = cb;
            s_subs[i].user_data = user_data;
            return i;
        }
    }
    return -1;
}

void Evt_Unsubscribe(int sub_id) {
    if (sub_id < 0 || sub_id >= MAX_EVENT_SUBS) return;
    memset(&s_subs[sub_id], 0, sizeof(EventSubscriber));
}

void Evt_UnsubscribeAll(void) {
    memset(s_subs, 0, sizeof(s_subs));
}

uint32_t Evt_GetSubscriberCount(void) {
    uint32_t c = 0;
    for (int i = 0; i < MAX_EVENT_SUBS; i++) {
        if (s_subs[i].active) c++;
    }
    return c;
}

int Evt_Emit(BO1EventType type, int32_t entity_id, int32_t source_id,
             int32_t arg0, int32_t arg1, float value, const char* text) {
    if (!s_evtInitialized || type == EVT_NONE) return 0;

    if (s_pending >= MAX_EVENT_QUEUE) {
        // Descartar o mais antigo para evitar deadlock de fila em rajadas
        s_head = (s_head + 1) % MAX_EVENT_QUEUE;
        s_pending--;
    }

    BO1Event* slot = &s_queue[s_tail];
    memset(slot, 0, sizeof(BO1Event));
    slot->type = type;
    slot->sequence_id = s_nextSeq++;
    slot->entity_id = entity_id;
    slot->source_id = source_id;
    slot->arg0 = arg0;
    slot->arg1 = arg1;
    slot->value = value;
    if (text) {
        strncpy(slot->text, text, sizeof(slot->text) - 1);
    }

    s_tail = (s_tail + 1) % MAX_EVENT_QUEUE;
    s_pending++;
    return 1;
}

uint32_t Evt_DispatchAll(void) {
    if (!s_evtInitialized) return 0;
    uint32_t count = 0;
    while (s_pending > 0) {
        BO1Event evt = s_queue[s_head];
        s_head = (s_head + 1) % MAX_EVENT_QUEUE;
        s_pending--;
        s_totalDispatched++;
        count++;

        for (int i = 0; i < MAX_EVENT_SUBS; i++) {
            if (!s_subs[i].active || !s_subs[i].callback) continue;
            if (s_subs[i].filter_type == EVT_NONE || s_subs[i].filter_type == evt.type) {
                s_subs[i].callback(&evt, s_subs[i].user_data);
            }
        }
    }
    return count;
}

uint32_t Evt_GetPendingCount(void) {
    return s_pending;
}

uint32_t Evt_GetTotalDispatched(void) {
    return s_totalDispatched;
}

// ============================================================================
// Comandos de Console Integrados da Fase 7 (bo1_cmd.h)
// ============================================================================

static void Cmd_SpawnZombie_f(void) {
    int zone_id = -1;
    if (Cmd_Argc() >= 2) {
        zone_id = atoi(Cmd_Argv(1));
    }
    gentity_s* z = Spawner_ForceSpawnZombie(zone_id);
    if (z) {
        printf("[CMD] Zumbi #%d spawnado na zona %d (HP=%d).\n", z->number, z->zone_id, z->health);
    } else {
        printf("[CMD] Nao foi possivel spawnar zumbi (zona inativa ou limite atingido).\n");
    }
}

static void Cmd_OpenDoor_f(void) {
    if (Cmd_Argc() < 2) {
        printf("[CMD] Uso: open_door <targetname>\n");
        return;
    }
    const char* name = Cmd_Argv(1);
    gentity_s* player = PW_GetPlayerEntity();
    if (Zone_OpenDoorByName(name, player)) {
        printf("[CMD] Porta \"%s\" aberta com sucesso!\n", name);
    } else {
        printf("[CMD] Falha ao abrir porta \"%s\" (pontos insuficientes ou ja aberta).\n", name);
    }
}

static void Cmd_GivePoints_f(void) {
    int pts = (Cmd_Argc() >= 2) ? atoi(Cmd_Argv(1)) : 1000;
    gentity_s* player = PW_GetPlayerEntity();
    if (player && player->client != nullptr) {
        player->client->score += pts;
        player->client->total_score += pts;
        GS_AddScore(pts);
        printf("[CMD] +%d pontos concedidos (Saldo atual: %d).\n", pts, player->client->score);
    }
}

static void Cmd_NextRound_f(void) {
    BO1GameSessionState gs = GS_GetSession();
    int next_r = gs.current_round + 1;
    GS_StartRound(next_r);
    Spawner_BeginRound(next_r);
    printf("[CMD] Avancado manualmente para Onda %d.\n", next_r);
}

static void Cmd_Gamestate_f(void) {
    BO1GameSessionState gs = GS_GetSession();
    printf("[CMD] GameState: %s (Prev: %s, Round: %d, Kills: %d, Transicoes: %d)\n",
           GS_StateName(gs.current_state), GS_StateName(gs.previous_state),
           gs.current_round, gs.total_kills, gs.transition_count);
}

static void Cmd_ListEntities_f(void) {
    BO1EntityStats st = G_GetEntityStats();
    printf("[CMD] Entidades Ativas: %u (Players=%u, Zumbis=%u, Interativas=%u, Spawned=%u, Freed=%u)\n",
           st.active_count, st.player_count, st.zombie_count,
           st.interactive_count, st.total_spawned, st.total_freed);
}

static void Cmd_ListZones_f(void) {
    uint32_t zc = Zone_GetCount();
    uint32_t dc = Zone_GetDoorCount();
    printf("[CMD] Zonas (%u) e Portas (%u):\n", zc, dc);
    for (uint32_t i = 0; i < zc; i++) {
        const BO1ZoneDef* z = Zone_GetById((int32_t)i);
        if (z) {
            printf("  - Zona %d (%s): %s | Spawners=%d | FastFile=%s\n",
                   z->zone_id, z->name, z->is_active ? "ATIVA" : "BLOQUEADA",
                   z->spawner_count, z->fastfile_name);
        }
    }
    for (uint32_t i = 0; i < dc; i++) {
        const BO1DoorLink* d = Zone_GetDoor((int32_t)i);
        if (d) {
            printf("  - Porta %d (%s): Z%d <-> Z%d | Custo=%d | %s\n",
                   d->door_id, d->targetname, d->zone_a, d->zone_b,
                   d->cost, d->is_open ? "ABERTA" : "FECHADA");
        }
    }
}

static void Cmd_AssetAudit_f(void) {
    BO1GameSessionState gs = GS_GetSession();
    BO1AssetAuditReport rep = Assets_AuditCurrent(gs.active_map);
    printf("[CMD] Auditoria de Assets (%s): %u/%u resolvidos, Faltando Obrig=%u, Ready=%d\n",
           rep.zone_name, rep.resolved_count, rep.total_dependencies,
           rep.missing_required_count, rep.ready_for_gameplay);
}

void BO1_Commands_RegisterPhase7(void) {
    Cmd_AddCommand("spawn_zombie", Cmd_SpawnZombie_f);
    Cmd_AddCommand("open_door", Cmd_OpenDoor_f);
    Cmd_AddCommand("give_points", Cmd_GivePoints_f);
    Cmd_AddCommand("next_round", Cmd_NextRound_f);
    Cmd_AddCommand("gamestate", Cmd_Gamestate_f);
    Cmd_AddCommand("list_entities", Cmd_ListEntities_f);
    Cmd_AddCommand("list_zones", Cmd_ListZones_f);
    Cmd_AddCommand("asset_audit", Cmd_AssetAudit_f);
}
