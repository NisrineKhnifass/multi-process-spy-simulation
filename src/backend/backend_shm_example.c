/**
 * @file backend_shm_example.c
 * @brief MINIMAL and INCOMPLETE implementation to test the monitor
 *
 * WARNING: This code is intentionally incomplete.
 * It only allows you to:
 * - Launch the monitor to see the interface
 * - Understand the principle of the API adapter
 * - See how to create/attach a POSIX shared memory segment
 *
 * This code MUST NOT be used for the actual project because it lacks:
 * - Any synchronization (semaphores, mutexes, atomics)
 * - Character management
 * - City/building management
 * - Log system
 * - Statistics
 * - All the simulation/business logic
 *
 * YOU MUST design and implement your own complete backend!
 */

#include "backend_shm_example.h"
#include "spy_monitor_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

/* 
 * --------------------------------------------------------------------------
 * Shared memory management functions stored in "libspy_shm_demo.a".
 * You have to implement your own functions!
 * --------------------------------------------------------------------------
 */

/* Create the shared memory segment (simulation side) */
extern shm_model_t *shm_create(void);
/* Attach to an existing shared memory segment (monitor side) */
extern shm_model_t *shm_attach(void);
/* Detach from shared memory */
extern int shm_detach(shm_model_t *shm);
/* Destroy the shared memory segment (simulation side) */
extern int shm_destroy(shm_model_t *shm);
/* Basic integrity check */
extern bool shm_check_integrity(const shm_model_t *shm);

/* -------------------------------------------------------------------------- */
/* API Adapter: FAKE implementation of the API functions                      */
/* -------------------------------------------------------------------------- */

/**
 * DUMMY EXAMPLE: returns a minimal state
 *
 * TODO: You MUST implement this function to ACTUALLY read values
 * from your shared memory using proper synchronization
 */
static int impl_get_simulation_state(void *context, simulation_state_t *state) {
    shm_model_t *shm = (shm_model_t *)context;

    if (!shm || !state) return -1;
    if (!shm_check_integrity(shm)) return -1;

    /* WARNING: No synchronization in this example! */
    state->current_turn = shm->current_turn;
    state->is_running = shm->is_running;
    state->network_dissolved = false;

    /* Basic time calculation (must be improved) */
    turn_to_time(state->current_turn, &state->day, &state->hour, &state->minute);

    return 0;
}

/**
 * DUMMY EXAMPLE: always returns "no building"
 *
 * TODO: You MUST implement real building/city access
 *
 * Note: position_t is defined in spy_monitor_api.h
 */
static int impl_get_building_at(void *context, position_t pos,
                                building_info_t *building) {
    if (!context || !building) return -1;

    /* Dummy data: empty city */
    building->type = BUILDING_NONE;
    building->capacity = 0;

    return 0;
}

/**
 * DUMMY EXAMPLE: always returns 0 characters
 *
 * TODO: Implement real character counting
 */
static int impl_get_characters_count_at(void *context, position_t pos) {
    if (!context) return -1;
    return 0;
}

/**
 * DUMMY EXAMPLE: always returns 0 total characters
 *
 * TODO: Implement real character storage and access
 */
static int impl_get_total_characters(void *context) {
    if (!context) return -1;
    return 0;
}

/**
 * DUMMY EXAMPLE: never returns a character
 *
 * TODO: Implement indexed access
 */
static int impl_get_character_by_index(void *context, int index,
                                      character_info_t *character) {
    (void)index;
    if (!context || !character) return -1;
    return -1;
}

/**
 * DUMMY EXAMPLE: never returns a character
 *
 * TODO: Implement access by unique ID
 */
static int impl_get_character_by_id(void *context, uint32_t id,
                                   character_info_t *character) {
    (void)id;
    if (!context || !character) return -1;
    return -1;
}

/**
 * DUMMY EXAMPLE: always returns 0 log entries
 *
 * TODO: Implement real logging system
 */
static int impl_get_log_count(void *context) {
    if (!context) return -1;
    return 0;
}

/**
 * DUMMY EXAMPLE: never returns a log entry
 *
 * TODO: Implement log reading
 */
static int impl_get_log_entry(void *context, int index, log_entry_t *entry) {
    (void)index;
    if (!context || !entry) return -1;
    return -1;
}

/**
 * API resource deletion
 *
 * Note: This receives a pointer to the full api struct, not only the context
 */
static void impl_destroy(struct spy_monitor_api *api) {
    if (api && api->context) {
        shm_detach((shm_model_t *)api->context);
    }
}

/* -------------------------------------------------------------------------- */
/* Internal API creation function                                             */
/* -------------------------------------------------------------------------- */

/**
 * Create the API structure from shared memory
 *
 * Initializes all function pointers with our dummy implementations.
 */
struct spy_monitor_api *create_api_from_shm(shm_model_t *shm) {
    spy_monitor_api_t *api;

    if (!shm) return NULL;

    api = malloc(sizeof(spy_monitor_api_t));
    if (!api) {
        perror("malloc");
        return NULL;
    }

    api->context = shm;
    api->impl_name = "shm-posix-backend";
    api->get_simulation_state = impl_get_simulation_state;
    api->get_building_at = impl_get_building_at;
    api->get_characters_count_at = impl_get_characters_count_at;
    api->get_total_characters = impl_get_total_characters;
    api->get_character_by_index = impl_get_character_by_index;
    api->get_character_by_id = impl_get_character_by_id;
    api->get_log_count = impl_get_log_count;
    api->get_log_entry = impl_get_log_entry;
    api->destroy = impl_destroy;

    return api;
}

/* -------------------------------------------------------------------------- */
/* Entry point for the monitor                                                */
/* -------------------------------------------------------------------------- */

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

