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

static void counterintel_step(shm_model_t *shm) {
    for (int i = 0; i < NB_CHARACTERS; i++) {
        character_info_t *c = &shm->characters[i];

        /* ignorer cases vides ou personnages éliminés */
        if (c->id == 0) continue;
        if (c->health_points == 0) continue;

        /* on ne surveille pas les citoyens */
        if (c->type == CHARACTER_CITIZEN) continue;

       /* la nuit tou ets suspect*/
        if (is_night(shm->hour)) {
            
            if (!(c->position.x == c->home.x &&
                  c->position.y == c->home.y)) {
                raise_suspicion(shm, i, "out at night");
            }
        }

        /* le jour */
        else {
            /* comptage du stationnement */
            if (c->activity == ACTIVITY_IDLE) {
                idle_turns[i]++;
            } else {
                idle_turns[i] = 0;
            }

            /* stationnement prolongé près d'une entreprise */
            if (idle_turns[i] >= 6 &&
                is_near_company(shm, c->position)) {
                raise_suspicion(shm, i, "loitering near company");
            }
        }

        if (suspicion[i] >= MAX_SUSPICION) {
            handle_arrest(shm, i);
        }
    }
}




int main(void) {
    shm_model_t *shm = shm_attach();
    if (!shm) {
        perror("shm_attach counterintelligence");
        return EXIT_FAILURE;
    }

    while (!atomic_load(&shm->shutdown_requested)) {
        sem_wait(&shm->mutex);
        counterintel_step(shm);
        sem_post(&shm->mutex);

        usleep(100000);
    }

    shm_detach(shm);
    return EXIT_SUCCESS;
}
