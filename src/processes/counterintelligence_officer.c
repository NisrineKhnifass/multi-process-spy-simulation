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
            if (b->public_info.type == BUILDING_COMPANY &&
                manhattan(pos, b->public_info.pos) <= 1) {
                return true;
            }
        }
    }
    return false;
}

static void increase_suspicion(shm_model_t *shm, character_info_t *c, const char *reason) {
    if (c->suspicion < SUSPICION_CONFIRMED_ENEMY) {
        c->suspicion++;
        c->is_suspected = true;

        char msg[128];
        snprintf(msg, sizeof(msg),
                 "Counterintel: %u suspicion -> %d (%s)",
                 c->id, c->suspicion, reason);
        add_log_entry_nolock(shm, EVENT_DETECTION, msg);
    }
}

static void handle_combat(shm_model_t *shm,
                          character_info_t *counter,
                          character_info_t *enemy)
{
    add_log_entry_nolock(shm, EVENT_COMBAT, "Counterintel combat engaged");

    bool enemy_has_license =
        (enemy->type == CHARACTER_SPY_AGENT_LICENSE_TO_KILL);

    /* Ennemi sans permis → victoire automatique */
    if (!enemy_has_license) {
        enemy->health_points = 0;
        shm->statistics.casualties++;
        add_log_entry_nolock(shm, EVENT_COMBAT, "Enemy arrested");
        return;
    }
    /* Ennemi avec permis → comparaison des PV */
    if (enemy->health_points > counter->health_points) {
        counter->health_points = 0;
        shm->statistics.casualties++;
        add_log_entry_nolock(shm, EVENT_COMBAT, "Counterintel killed");
    } else {
        enemy->health_points = 0;
        shm->statistics.casualties++;
        add_log_entry_nolock(shm, EVENT_COMBAT, "Enemy neutralized");
    }
}


static void counterintel_step(shm_model_t *shm) {

    /* Trouver le contre-espion */
    character_info_t *counter = NULL;
    for (int i = 0; i < NB_CHARACTERS; i++) {
        if (shm->characters[i].type == CHARACTER_COUNTER_OFFICER &&
            shm->characters[i].health_points > 0) {
            counter = &shm->characters[i];
            break;
        }
    }
    if (!counter) return;

    for (int i = 0; i < NB_CHARACTERS; i++) {
        character_info_t *c = &shm->characters[i];

        if (c->id == 0 || c->health_points == 0) continue;
        if (c->type == CHARACTER_CITIZEN) continue;
        if (c == counter) continue;

        /* night */
        if (is_night(shm->hour)) {
            if (c->position.x != c->home.x ||
                c->position.y != c->home.y) {
                increase_suspicion(shm, c, "out at night");
            }
        }
        /* day*/
        else {
            if (c->activity == ACTIVITY_IDLE) {
                c->turns_immobile++;
            } else {
                c->turns_immobile = 0;
            }

            if (c->turns_immobile >= 6 &&
                is_near_company(shm, c->position)) {
                increase_suspicion(shm, c, "loitering near company");
            }
        }

        /*fight */
        if (c->suspicion == SUSPICION_CONFIRMED_ENEMY &&
            c->position.x == counter->position.x &&
            c->position.y == counter->position.y) {
            handle_combat(shm, counter, c);
        }
    }
}


int main(void) {
    shm_model_t *shm = shm_attach();
    if (!shm) {
        perror("counterintelligence shm_attach");
        return EXIT_FAILURE;
    }

    while (!atomic_load(&shm->shutdown_requested)) {
        sem_wait(&shm->mutex);
        counterintel_step(shm);
        sem_post(&shm->mutex);

        usleep(100000); /* 100 ms */
    }

    shm_detach(shm);
    return EXIT_SUCCESS;
}