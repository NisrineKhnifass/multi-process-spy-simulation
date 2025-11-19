#ifndef BACKEND_SHM_H
#define BACKEND_SHM_H

#include "spy_monitor_api.h"

/**
 * YOU MUST design your own structure!
 */

typedef struct {
    building_info_t building[7][7];
} city;

typedef struct {
    position_t position;
    char * message;
} mailbox;

typedef struct {
	city my_city;
    mailbox my_mailbox;
    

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

#endif /* BACKEND_SHM_H */
