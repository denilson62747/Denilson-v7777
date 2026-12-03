#include "bo1_gamestate.h"
#include "bo1_events.h"
#include <stdio.h>
#include <string.h>

static BO1GameSessionState s_session;
static int s_gsInitialized = 0;

const char* GS_StateName(BO1GameStateId state) {
    switch (state) {
        case GS_BOOT: return "BOOT";
        case GS_FRONTEND_MENU: return "FRONTEND_MENU";
        case GS_LOADING_ZONE: return "LOADING_ZONE";
        case GS_COUNTDOWN: return "COUNTDOWN";
        case GS_PLAYING: return "PLAYING";
        case GS_PAUSED: return "PAUSED";
        case GS_ROUND_INTERMISSION: return "ROUND_INTERMISSION";
        case GS_GAME_OVER: return "GAME_OVER";
        case GS_SHUTDOWN: return "SHUTDOWN";
        default: return "UNKNOWN";
    }
}

void GS_Init(void) {
    memset(&s_session, 0, sizeof(s_session));
    s_session.current_state = GS_BOOT;
    s_session.previous_state = GS_BOOT;
    strncpy(s_session.active_map, "none", sizeof(s_session.active_map) - 1);
    s_gsInitialized = 1;
    printf("[BO1 GAMESTATE] Maquina de Estados inicializada (Estado: BOOT).\n");
}

void GS_Shutdown(void) {
    if (s_gsInitialized) {
        GS_SetState(GS_SHUTDOWN, "engine_shutdown");
        s_gsInitialized = 0;
    }
}

int GS_CanTransition(BO1GameStateId from_state, BO1GameStateId to_state) {
    if (from_state == to_state) return 1;
    if (to_state == GS_SHUTDOWN) return 1;

    switch (from_state) {
        case GS_BOOT:
            return (to_state == GS_FRONTEND_MENU || to_state == GS_LOADING_ZONE);
        case GS_FRONTEND_MENU:
            return (to_state == GS_LOADING_ZONE || to_state == GS_PLAYING);
        case GS_LOADING_ZONE:
            return (to_state == GS_COUNTDOWN || to_state == GS_PLAYING || to_state == GS_FRONTEND_MENU);
        case GS_COUNTDOWN:
            return (to_state == GS_PLAYING || to_state == GS_PAUSED || to_state == GS_FRONTEND_MENU);
        case GS_PLAYING:
            return (to_state == GS_PAUSED || to_state == GS_ROUND_INTERMISSION ||
                    to_state == GS_GAME_OVER || to_state == GS_FRONTEND_MENU || to_state == GS_LOADING_ZONE);
        case GS_PAUSED:
            return (to_state == GS_PLAYING || to_state == GS_ROUND_INTERMISSION ||
                    to_state == GS_FRONTEND_MENU || to_state == GS_GAME_OVER);
        case GS_ROUND_INTERMISSION:
            return (to_state == GS_PLAYING || to_state == GS_PAUSED || to_state == GS_GAME_OVER);
        case GS_GAME_OVER:
            return (to_state == GS_FRONTEND_MENU || to_state == GS_LOADING_ZONE || to_state == GS_COUNTDOWN);
        case GS_SHUTDOWN:
            return (to_state == GS_BOOT);
        default:
            return 0;
    }
}

int GS_SetState(BO1GameStateId new_state, const char* reason) {
    if (!s_gsInitialized) return 0;
    if (!GS_CanTransition(s_session.current_state, new_state)) {
        fprintf(stderr, "[BO1 GAMESTATE] Transicao bloqueada: %s -> %s (%s)\n",
                GS_StateName(s_session.current_state), GS_StateName(new_state), reason ? reason : "none");
        return 0;
    }

    if (s_session.current_state != new_state) {
        s_session.previous_state = s_session.current_state;
        s_session.current_state = new_state;
        s_session.state_elapsed_sec = 0.0f;
        s_session.transition_count++;

        printf("[BO1 GAMESTATE] %s -> %s (motivo: %s)\n",
               GS_StateName(s_session.previous_state),
               GS_StateName(new_state),
               reason ? reason : "manual");

        Evt_Emit(EVT_GAME_STATE_CHANGED, -1, -1,
                 (int32_t)s_session.previous_state, (int32_t)new_state, 0.0f,
                 reason ? reason : GS_StateName(new_state));
    }
    return 1;
}

int GS_Pause(void) {
    if (!s_gsInitialized) return 0;
    if (s_session.current_state == GS_PLAYING || s_session.current_state == GS_ROUND_INTERMISSION ||
        s_session.current_state == GS_COUNTDOWN) {
        return GS_SetState(GS_PAUSED, "user_pause");
    }
    return 0;
}

int GS_Resume(void) {
    if (!s_gsInitialized || s_session.current_state != GS_PAUSED) return 0;
    BO1GameStateId target = (s_session.previous_state == GS_ROUND_INTERMISSION)
                                ? GS_ROUND_INTERMISSION
                                : GS_PLAYING;
    return GS_SetState(target, "user_resume");
}

void GS_SetActiveMap(const char* map_name) {
    if (!map_name) return;
    strncpy(s_session.active_map, map_name, sizeof(s_session.active_map) - 1);
    s_session.active_map[sizeof(s_session.active_map) - 1] = '\0';
}

void GS_StartRound(int32_t round_number) {
    if (!s_gsInitialized) return;
    s_session.current_round = round_number;
    s_session.intermission_remaining_sec = 0.0f;
    if (s_session.current_state != GS_PLAYING) {
        GS_SetState(GS_PLAYING, "round_started");
    }
    Evt_Emit(EVT_ROUND_STARTED, -1, -1, round_number, 0, 0.0f, "round_start");
}

void GS_BeginRoundIntermission(float duration_sec) {
    if (!s_gsInitialized) return;
    s_session.intermission_remaining_sec = duration_sec > 0.0f ? duration_sec : 3.0f;
    GS_SetState(GS_ROUND_INTERMISSION, "wave_cleared");
    Evt_Emit(EVT_ROUND_ENDED, -1, -1, s_session.current_round, s_session.total_kills, duration_sec, "round_end");
}

void GS_RecordKill(int32_t points_awarded) {
    s_session.total_kills++;
    s_session.total_score += points_awarded;
}

void GS_AddScore(int32_t points) {
    s_session.total_score += points;
}

void GS_Update(float delta_time) {
    if (!s_gsInitialized || delta_time <= 0.0f) return;

    s_session.state_elapsed_sec += delta_time;

    if (s_session.current_state == GS_PLAYING || s_session.current_state == GS_ROUND_INTERMISSION) {
        s_session.total_match_sec += delta_time;
    }

    if (s_session.current_state == GS_COUNTDOWN) {
        s_session.countdown_remaining_sec -= delta_time;
        if (s_session.countdown_remaining_sec <= 0.0f) {
            s_session.countdown_remaining_sec = 0.0f;
            GS_StartRound(s_session.current_round <= 0 ? 1 : s_session.current_round);
        }
    } else if (s_session.current_state == GS_ROUND_INTERMISSION) {
        s_session.intermission_remaining_sec -= delta_time;
        if (s_session.intermission_remaining_sec <= 0.0f) {
            s_session.intermission_remaining_sec = 0.0f;
            GS_StartRound(s_session.current_round + 1);
        }
    }
}

BO1GameSessionState GS_GetSession(void) {
    return s_session;
}
