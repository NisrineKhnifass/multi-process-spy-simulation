#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdatomic.h>
#include <stdbool.h>

#include "backend_shm.h"

#define MAX_SUSPICION 3
/*niveau de suspicion*/
static int suspicion[NB_CHARACTERS];
/* Nombre de tours consécutifs passés immobile (jour uniquement) */
static int idle_turns[NB_CHARACTERS];

static bool is_night(uint8_t hour) {
    return (hour >= 20 || hour < 6);
}

static int manhattan(position_t a, position_t b) {
    return abs(a.x - b.x) + abs(a.y - b.y);
}

static bool is_near_company(shm_model_t *shm, position_t pos) {
    for (int x = 0; x < 7; x++) {
        for (int y = 0; y < 7; y++) {
            internal_building_t *b = &shm->city.cells[x][y];
            if (b->public_info.type == BUILDING_COMPANY) {
                if (manhattan(pos, b->public_info.pos) <= 1) {
                    return true;
                }
            }
        }
    }
    return false;
}

static void raise_suspicion(shm_model_t *shm, int idx, const char *reason) {
    if (suspicion[idx] < MAX_SUSPICION) {
                suspicion[idx]++;
                char msg[128];
                snprintf(msg, sizeof(msg),
                    "Counterintel: character %u suspicious (%d) – %s",
                    shm->characters[idx].id,
                    suspicion[idx],
                    reason);
                add_log_entry_nolock(shm, EVENT_ALERT, msg);
    }
}


static void handle_arrest(shm_model_t *shm, int idx) {
    character_info_t *c = &shm->characters[idx];

    /* Retirer le personnage de la simulation */
    c->health_points = 0;
    

    char msg[128];
    snprintf(msg, sizeof(msg),
             "Counterintel: character %u arrested",
             c->id);

    add_log_entry_nolock(shm, EVENT_INFO, msg);
}



int main(int argc, char *argv[]) {
    if (!shm_attach()) {
        fprintf(stderr, "SHM not ready yet (stub)\n");
    }
    puts("Process stub running.");
    return EXIT_SUCCESS;
}
