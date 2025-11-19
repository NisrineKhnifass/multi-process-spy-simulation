/**
 * @file backend_shm_example.h
 * @brief MINIMAL and INCOMPLETE backend example to test the monitor
 *
 * WARNING: This example is intentionally simplified and NOT intended
 * to represent a complete or optimal implementation. It only serves to:
 *
 * 1. Demonstrate how to create/attach a POSIX shared memory segment
 * 2. Illustrate the principle of the API adapter
 * 3. Allow testing that the monitor launches correctly
 *
 * YOU MUST design your own shared memory structure and your own
 * synchronization strategy. This example has NO synchronization,
 * NO robust error handling, and only dummy data.
 *
 * DO NOT USE as-is for the project!
 */

#ifndef BACKEND_SHM_EXAMPLE_H
#define BACKEND_SHM_EXAMPLE_H

#include "spy_monitor_api.h"
#include <stdatomic.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/types.h>

/* Shared memory name (mandatory project constraint) */
#define SHM_NAME "/spy_simulation_shm"

/* Magic number used for integrity checking */
#define MAGIC_NUMBER 0xDEADBEEF

/**
 * MINIMAL and INCOMPLETE structure
 *
 * This structure contains only what is strictly necessary
 * for the monitor to run. It is NOT suited for a real simulation because:
 *
 * - No synchronization (no semaphore, mutex, or atomic usage)
 * - Fixed and non-extensible structure
 * - No logging system
 * - No statistics management
 * - No surveillance system
 * - Naive data layout
 *
 * YOU MUST design your own structure!
 */
typedef struct {
    uint32_t magic_number;
    uint32_t current_turn;
    bool     is_running;
    atomic_uchar day;
    atomic_uchar hour;
    atomic_uchar minute;
    simulation_stats_t stats;

    /* You MUST design the rest:
     * - How will you represent the city?
     * - How will you store characters?
     * - How will you manage logs?
     * - How will you synchronize access?
     * - What locking granularity will you choose?
     */

} shm_model_t;

/**
 * @brief Creates the shared memory segment (simulation side).
 */
shm_model_t *shm_create(void);

/**
 * @brief Attaches to an existing shared memory segment (monitor side).
 */
shm_model_t *shm_attach(void);

/**
 * @brief Detaches from shared memory.
 */
int shm_detach(shm_model_t *shm);

/**
 * @brief Destroys the shared memory segment (simulation side).
 */
int shm_destroy(shm_model_t *shm);

/**
 * @brief Basic integrity check.
 */
bool shm_check_integrity(const shm_model_t *shm);

/**
 * Forward declaration for the monitor API.
 * (complete definition in spy_monitor_api.h)
 */
struct spy_monitor_api;

/**
 * Creates the API structure from shared memory
 * (function used by the loader to initialize the API).
 */
struct spy_monitor_api *create_api_from_shm(shm_model_t *shm);

#endif /* BACKEND_SHM_EXAMPLE_H */
