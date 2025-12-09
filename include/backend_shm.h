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
    building_info_t building[7][7];
} city_t;

typedef struct {
    position_t position;
    char message[MAILBOX_MSG_MAX_LEN];
    bool has_message;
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

/**
 * @brief Obtient le nombre total de personnages
 * 
 * @details La fonction compte uniquement les personnages vivants (santé > 0 et ID valide)
 * 
 * @note L'accès au tableau de characters de la mémoire partagée est protégé par le sémaphore
 * 
 * @param context Pointeur générique vers la structure shm
 * 
 * @return Le nombre total de personnage actif
 */
/*static int get_total_characters(void *context) ;*/



/**
 * @brief Obtient les informations d'un personnage par son ID
 * 
 * @details La fonction recherche le personnage correspondant à l'ID fourni
 *          dans le tableau de personnages de la mémoire partagée.
 * 
 * @note L'accès au tableau de personnages est protégé par le sémaphore
 * 
 * @param context Pointeur générique vers la structure shm
 * @param id ID du personnage à rechercher
 * @param character Pointeur vers la structure character_info_t où les informations seront stockées
 * 
 * @return 
 *  - 0 si le personnage a été trouvé et les informations ont été copiées
 *  - -1 si le contexte est invalide, le personnage n'a pas été trouvé, ou une erreur s'est produite
 */
/*static int get_character_by_id(void *context, uint32_t id,
                                   character_info_t *character);*/

#endif /* BACKEND_SHM_H */

