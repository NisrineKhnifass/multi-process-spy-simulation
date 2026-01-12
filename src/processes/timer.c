#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdbool.h>
#include <signal.h>

#include "backend_shm.h"

static shm_model_t *global_shm = NULL;

void sigint_handler(int signum) {
    if (global_shm) {
        atomic_store(&global_shm->shutdown_requested, true);
    }
}
static void init_timer(shm_model_t *shm) {
    shm->current_turn = 0;
    shm->day = 0;
    shm->hour = 0;
    shm->minute = 0;
    return;
}

static void handle_time(shm_model_t*shm){
    shm->minute+=10;
    if (shm->minute >= 60){
        shm->minute = shm->minute % 60;
        shm->hour++;
    }
    if (shm->hour >= 24){
        shm->hour = shm->hour % 24;
        shm->day++;
    }
}

static bool is_end(int turn){
    return turn >=2016 ;
}
int main(int argc, char *argv[]) {
    shm_model_t *shm;

    shm = shm_attach();

    if (!shm) {
        printf("[TIMER] SHM not found. Creating...\n");
        shm = shm_create();
        if (!shm) {
            fprintf(stderr, "[TIMER] Failed to create SHM\n");
            return EXIT_FAILURE;
        }
    }

    global_shm = shm;            
    signal(SIGINT, sigint_handler);

    init_timer(shm);

    while (!atomic_load(&shm->shutdown_requested)) {
        sem_wait(&shm->mutex);

        if (shm->current_turn % 100 == 0) {
            printf("[TIMER] Turn %d\n", shm->current_turn);
        }

        if (is_end(shm->current_turn)) {
            printf("[TIMER] Turn %d reached limit. Requesting shutdown...\n", shm->current_turn);
            atomic_store(&shm->shutdown_requested, true);
            sem_post(&shm->mutex);
            break;
        }

        shm->current_turn++;
        handle_time(shm);

        sem_post(&shm->mutex);
        usleep(100000); 

    shm_detach(shm);
    return EXIT_SUCCESS;
    }
}