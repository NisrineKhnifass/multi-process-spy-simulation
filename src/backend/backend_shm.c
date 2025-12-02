#include "backend_shm.h"
#include "spy_monitor_api.h"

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

/**
 * DUMMY EXAMPLE: always returns "no building"
 *
 * TODO: You MUST implement real building/city access
 *
 * Note: position_t is defined in spy_monitor_api.h
 */
static int get_building_at(void *context, position_t pos,
                                building_info_t *building) {
                                    
    if (!context || !building) return -1;

    /* Dummy data: empty city */
    building->type = BUILDING_NONE;
    building->capacity = 0;

    return 0;
}
