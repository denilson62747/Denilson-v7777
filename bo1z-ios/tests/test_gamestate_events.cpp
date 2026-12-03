#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "bo1_memory.h"
#include "bo1_cmd.h"
#include "bo1_events.h"
#include "bo1_gamestate.h"
#include "bo1_entity.h"
#include "bo1_zones.h"
#include "bo1_spawner.h"
#include "bo1_assets.h"
#include "bo1_player_weapons.h"

typedef struct {
    int state_changes;
    int round_starts;
    int zombie_spawns;
    BO1GameStateId last_state;
} EventTestCounter;

static void OnAnyEvent(const BO1Event* evt, void* user_data) {
    EventTestCounter* c = (EventTestCounter*)user_data;
    if (evt->type == EVT_GAME_STATE_CHANGED) {
        c->state_changes++;
        c->last_state = (BO1GameStateId)evt->arg1;
    } else if (evt->type == EVT_ROUND_STARTED) {
        c->round_starts++;
    } else if (evt->type == EVT_ENTITY_SPAWNED && evt->arg0 == ET_ZOMBIE) {
        c->zombie_spawns++;
    }
}

int main() {
    printf("[TESTE FASE 7] 2. Maquina de Estados, Barramento de Eventos e Comandos...\n");

    assert(Hunk_Init(16 * 1024 * 1024) == 1);
    Cmd_Init();
    Evt_Init();
    GS_Init();
    DB_Init();
    Assets_Init();
    assert(G_InitEntities() == 1);
    Zone_Init();
    Spawner_Init();
    PW_Init();
    BO1_Commands_RegisterPhase7();

    EventTestCounter counter;
    memset(&counter, 0, sizeof(counter));
    int sub_id = Evt_Subscribe(EVT_NONE, OnAnyEvent, &counter);
    assert(sub_id >= 0);

    // 1. Transição inválida BOOT -> GAME_OVER deve ser bloqueada
    assert(GS_SetState(GS_GAME_OVER, "invalid_jump") == 0);
    assert(GS_GetSession().current_state == GS_BOOT);

    // 2. Transições válidas BOOT -> FRONTEND_MENU -> LOADING_ZONE -> COUNTDOWN -> PLAYING
    assert(GS_SetState(GS_FRONTEND_MENU, "boot_ok") == 1);
    assert(GS_SetState(GS_LOADING_ZONE, "load_test") == 1);
    assert(GS_SetState(GS_COUNTDOWN, "assets_ready") == 1);

    // Simular countdown expirar via GS_Update
    GS_Update(0.5f);
    assert(GS_GetSession().current_state == GS_PLAYING);
    assert(GS_GetSession().current_round == 1);

    // 3. Pausa e retomada preservando estado
    assert(GS_Pause() == 1);
    assert(GS_GetSession().current_state == GS_PAUSED);
    assert(GS_Resume() == 1);
    assert(GS_GetSession().current_state == GS_PLAYING);

    // 4. Testar integração com comandos de console
    float pos[3] = { 0.0f, 0.0f, 0.0f };
    Zone_LoadMapLayout("test_map");
    PW_SpawnPlayer(pos);
    Spawner_BeginRound(1);

    Cbuf_AddText("give_points 2000\nspawn_zombie 0\nnext_round\ngamestate\n");
    Cbuf_Execute();

    uint32_t dispatched = Evt_DispatchAll();
    assert(dispatched > 0);
    assert(counter.state_changes >= 5);
    assert(counter.round_starts >= 2);
    assert(counter.zombie_spawns >= 1);
    assert(GS_GetSession().current_round == 2);
    assert(PW_GetHUDState().score == 2500);

    PW_Shutdown();
    Spawner_Shutdown();
    Zone_Shutdown();
    G_ShutdownEntities();
    Assets_Shutdown();
    DB_Shutdown();
    GS_Shutdown();
    Evt_Shutdown();
    Hunk_Shutdown();

    printf("[PASSOU] test_gamestate_events validado com sucesso (Eventos despachados: %u)!\n", dispatched);
    return 0;
}
