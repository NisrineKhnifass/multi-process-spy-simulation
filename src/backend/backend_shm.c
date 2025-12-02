#include "backend_shm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

/* ------------------------------------------------------------------ */
/* Small internal helper                                               */
/* ------------------------------------------------------------------ */
static inline void set_nosys(void) {
    errno = ENOSYS; /* Function not implemented */
}


/* ------------------------------------------------------------------ */
/* SHM management stubs (to be implemented).                          */
/* ------------------------------------------------------------------ */

shm_model_t *shm_create(void) {
    set_nosys();
    return NULL;
}

shm_model_t *shm_attach(void) {
    set_nosys();
    return NULL;
}

int shm_detach(shm_model_t *shm) {
    (void)shm;
    set_nosys();
    return -1;
}

int shm_destroy(shm_model_t *shm) {
    (void)shm;
    set_nosys();
    return -1;
}

bool shm_check_integrity(const shm_model_t *shm) {
    return false;
}

/* -------------------------------------------------------------------------- */
/* Internal API creation function                                             */
/* -------------------------------------------------------------------------- */

/**
 * @brief Creates the API structure from shared memory
 *
 * Initializes all function pointers with our dummy implementations.
 */
struct spy_monitor_api *create_api_from_shm(shm_model_t *shm) {
    /* TODO */
    return NULL;
}

/* -------------------------------------------------------------------------- */
/* API Adapter: implementation of the API functions                      */
/* -------------------------------------------------------------------------- */

/**
 * DUMMY EXAMPLE: returns a minimal state
 *
 * TODO: You MUST implement this function to ACTUALLY read values
 * from your shared memory using proper synchronization
 */
static int get_simulation_state(void *context, simulation_state_t *state) {
    shm_model_t *shm = (shm_model_t *)context;
    if (!shm || !state) return -1;
    if (!shm_check_integrity(shm)) return -1;
    sem_wait(&shm->mutex);//Verouille 

    /* WARNING: No synchronization in this example! */
    state->current_turn = shm->current_turn;
    state->day=shm->day;
    state->hour=shm->hour;
    state->minute=shm->minute;
    state->is_running = shm->is_running;
    state->network_dissolved = false;
    state->stats=shm->global_state;


    /* Basic time calculation (must be improved) */
    turn_to_time(state->current_turn, &state->day, &state->hour, &state->minute);
    sem_post(&shm->mutex);//libére
    return 0;
}

/**
 * Function called by the monitor to obtain the API
 *
 * This is the ONLY entry point known by monitor.c
 * It must:
 * 1. Attach to shared memory
 * 2. Check memory integrity
 * 3. Create and populate the API
 * 4. Return it to the monitor
 */
spy_monitor_api_t *backend_shm_create_api(void) {
    shm_model_t *shm;

    /* Attach shared memory */
    shm = shm_attach();
    if (!shm) {
        fprintf(stderr, "Error: failed to attach shared memory\n");
        return NULL;
    }

    /* Check integrity */
    if (!shm_check_integrity(shm)) {
        fprintf(stderr, "Error: shared memory corrupted (invalid magic number)\n");
        shm_detach(shm);
        return NULL;
    }

    /* Build the API */
    return create_api_from_shm(shm);
}
