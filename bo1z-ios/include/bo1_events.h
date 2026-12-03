#pragma once

#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Typed Event Bus & Engine Command Bridge (Fase 7)
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_EVENT_QUEUE     256
#define MAX_EVENT_SUBS      32

typedef enum {
    EVT_NONE = 0,
    EVT_GAME_STATE_CHANGED = 1,
    EVT_ZONE_UNLOCKED = 2,
    EVT_DOOR_OPENED = 3,
    EVT_ENTITY_SPAWNED = 4,
    EVT_ENTITY_DAMAGED = 5,
    EVT_ENTITY_KILLED = 6,
    EVT_WEAPON_FIRED = 7,
    EVT_WEAPON_RELOADED = 8,
    EVT_ROUND_STARTED = 9,
    EVT_ROUND_ENDED = 10,
    EVT_ASSET_MISSING = 11,
    EVT_PLAYER_DOWNED = 12,
    EVT_COUNT = 13
} BO1EventType;

typedef struct {
    BO1EventType type;
    uint32_t sequence_id;
    int32_t entity_id;
    int32_t source_id;
    int32_t arg0;
    int32_t arg1;
    float value;
    char text[64];
} BO1Event;

typedef void (*BO1EventCallback)(const BO1Event* evt, void* user_data);

void Evt_Init(void);
void Evt_Shutdown(void);

int  Evt_Subscribe(BO1EventType filter_type, BO1EventCallback cb, void* user_data);
void Evt_Unsubscribe(int sub_id);
void Evt_UnsubscribeAll(void);
uint32_t Evt_GetSubscriberCount(void);

int  Evt_Emit(BO1EventType type, int32_t entity_id, int32_t source_id,
              int32_t arg0, int32_t arg1, float value, const char* text);
uint32_t Evt_DispatchAll(void);

uint32_t Evt_GetPendingCount(void);
uint32_t Evt_GetTotalDispatched(void);
const char* Evt_TypeName(BO1EventType type);

// Registra comandos de console integrados para entidades, zonas, ondas, estados e auditoria
void BO1_Commands_RegisterPhase7(void);

#ifdef __cplusplus
}
#endif
