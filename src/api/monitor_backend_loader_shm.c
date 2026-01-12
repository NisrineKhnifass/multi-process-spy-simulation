/**
 * @file monitor_backend_loader_shm.c
 * @brief Loader used by the monitor to obtain an API bound to the SHM backend
 */

#include "spy_monitor_api.h"
#include "backend_shm_example.h"
#include <stdio.h>
  
/* The monitor calls this symbol (keep the name stable in monitor.c) */
spy_monitor_api_t *monitor_backend_create_api_from_shm(void) {
    shm_model_t *shm = shm_attach();
    if (!shm) {
        fprintf(stderr, "[loader] cannot attach to SHM '%s'\n", SHM_NAME);
        return NULL;
    }
    if (!shm_check_integrity(shm)) {
        fprintf(stderr, "[loader] SHM integrity check failed\n");
        shm_detach(shm);
        return NULL;
    }
    return create_api_from_shm(shm);
}
