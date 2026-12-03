#pragma once

#include <stdint.h>
#include <stddef.h>

// ============================================================================
// BO1 Zombies iOS — Game State Machine (Fase 7)
// Gerenciamento formal do ciclo de vida da sessão, pausas e transições de onda
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    GS_BOOT = 0,
    GS_FRONTEND_MENU = 1,
    GS_LOADING_ZONE = 2,
    GS_COUNTDOWN = 3,
    GS_PLAYING = 4,
    GS_PAUSED = 5,
    GS_ROUND_INTERMISSION = 6,
    GS_GAME_OVER = 7,
    GS_SHUTDOWN = 8,
    GS_COUNT = 9
} BO1GameStateId;

typedef struct {
    BO1GameStateId current_state;
    BO1GameStateId previous_state;
    int32_t current_round;
    int32_t total_kills;
    int32_t total_score;
    float state_elapsed_sec;
    float total_match_sec;
    float countdown_remaining_sec;
    float intermission_remaining_sec;
    char active_map[64];
    int32_t transition_count;
} BO1GameSessionState;

void GS_Init(void);
void GS_Shutdown(void);

// Transição validada entre estados; retorna 1 em sucesso, 0 se inválida
int  GS_CanTransition(BO1GameStateId from_state, BO1GameStateId to_state);
int  GS_SetState(BO1GameStateId new_state, const char* reason);
int  GS_Pause(void);
int  GS_Resume(void);

// Tick e controle de rodada
void GS_Update(float delta_time);
void GS_SetActiveMap(const char* map_name);
void GS_StartRound(int32_t round_number);
void GS_BeginRoundIntermission(float duration_sec);
void GS_RecordKill(int32_t points_awarded);
void GS_AddScore(int32_t points);

const char* GS_StateName(BO1GameStateId state);
BO1GameSessionState GS_GetSession(void);

#ifdef __cplusplus
}
#endif
