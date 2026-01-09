#ifndef BACKEND_SHM_H
#define BACKEND_SHM_H

#define SHM_NAME "/spy_simulation_shm"

#define SHM_MAGIC_NUMBER   0xDEADBEEF
#define LOG_CAPACITY       1000
#define NB_CHARACTERS 132
#define MAILBOX_MSG_MAX_LEN 256

#include "spy_monitor_api.h"
#include <stdatomic.h>
#include <pthread.h>
#include <semaphore.h>



/**
 * YOU MUST design your own structure!
 */
typedef struct {
    int nb_crucial;
    int nb_strong;
    int nb_medium;
    int nb_low;
    int nb_very_low;
} company_intel_t;

typedef struct {
    building_info_t public_info; // Ce que le moniteur voit
    company_intel_t intelligence; // Ce que les espions volent (pour les entreprises)
    int32_t last_robbed_turn; // Turn number of last robbery (to enforce 48h cooldown)
} internal_building_t;

typedef struct {
    internal_building_t cells[7][7]; 
} city_t;

#define MAILBOX_CAPACITY 10

typedef struct {
    position_t position;
    char messages[MAILBOX_CAPACITY][MAILBOX_MSG_MAX_LEN];
    int count;
} mailbox_t;

typedef struct {
    log_entry_t logs[LOG_CAPACITY]; //tamoon circulaire
    size_t log_head; // index sur la prochaine écriture , tampon circulaire
    size_t log_count; //nombre d'entree valide
} log_t;

typedef struct {
    uint32_t magic_number;
    uint32_t current_turn;
    atomic_bool shutdown_requested;
    bool     is_running;
    atomic_uchar day;
    atomic_uchar hour;
    atomic_uchar minute;

    simulation_state_t global_state;
    simulation_stats_t statistics;

    city_t city;
    character_info_t characters[NB_CHARACTERS];
    
    struct {
        char content[MAILBOX_MSG_MAX_LEN];
        information_importance_t importance; 
        bool has_message;
    } stolen_messages[NB_CHARACTERS];

    mailbox_t mailbox;

    log_t log;   
    sem_t mutex;

    //on met un mutex la ou plusieur processus écrivent

    // pthread_mutex_t state_mutex; // car plusieurs processus peuvent modifier l'état
    // pthread_mutex_t city_mutex; // car plusieur processus modifie la ville en même temps
    // pthread_mutex_t characters_mutex;
    // pthread_mutex_t logs_mutex;

 	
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

extern void init_city_map(shm_model_t *shm);
int add_log_entry(void *context, event_type_t type, const char *message);
int add_log_entry_nolock(shm_model_t *shm, event_type_t type, const char *message);

#endif /* BACKEND_SHM_H */

