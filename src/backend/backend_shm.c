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
#include <mqueue.h>
#define MQ_NAME "/mq_spies"

static void myturn_to_time(uint32_t turn, uint8_t *day, uint8_t *hour, uint8_t *minute) {
    if (!day || !hour || !minute) return;
    const uint32_t total_minutes = turn * 10U;
    *day = (uint8_t)(total_minutes / (24U*60U));
    const uint32_t remaining = total_minutes % (24U*60U);
    *hour = (uint8_t)(remaining / 60U);
    *minute = (uint8_t)(remaining % 60U);
}

/* ------------------------------------------------------------------ */
/* Small internal helper                                               */
/* ------------------------------------------------------------------ */

static inline void set_nosys(void) {
    errno = ENOSYS; /* Function not implemented */
}

/* Local version of turn_to_time for student apps */
#define turn_to_time ____turn_to_time_local
static void turn_to_time(uint32_t turn, uint8_t *day, uint8_t *hour, uint8_t *minute) {
    if (!day || !hour || !minute) {
        return;
    }

    /* One turn = 10 minutes */
    const uint32_t total_minutes = turn * 10U;

    *day = (uint8_t)(total_minutes / (24U * 60U));

    const uint32_t remaining = total_minutes % (24U * 60U);
    *hour = (uint8_t)(remaining / 60U);
    *minute = (uint8_t)(remaining % 60U);
}



/* ------------------------------------------------------------------ */
/* SHM management stubs (to be implemented).                          */
/* ------------------------------------------------------------------ */

shm_model_t *shm_create(void) {
    int shmd;
    shm_model_t *shm;
    
    shmd = shm_open(SHM_NAME, O_CREAT|O_RDWR|O_EXCL, 0666);
    if (shmd == -1) {
        perror("shm_open (shm_create)");
        return NULL;
    }

    if (ftruncate(shmd, sizeof(shm_model_t)) == -1) {
        perror("ftruncate");
        close(shmd);
        shm_unlink(SHM_NAME);
        return NULL;
    }

    shm = mmap(NULL, sizeof(shm_model_t), PROT_READ | PROT_WRITE, MAP_SHARED, shmd, 0);
    close(shmd);

    if (shm == MAP_FAILED) {
        perror("mmap (shm_create)");
        shm_unlink(SHM_NAME);
        return NULL;
    }

    memset(shm, 0, sizeof(shm_model_t));
    shm->magic_number = SHM_MAGIC_NUMBER;

    if (sem_init(&shm->mutex, 1, 1) == -1) {
        perror("sem_init");
        shm_detach(shm);
        shm_unlink(SHM_NAME);
        return NULL;
    }

    return shm;
}

shm_model_t *shm_attach(void) {
    int shmd;
    shm_model_t *shm;

    shmd = shm_open(SHM_NAME, O_RDWR, 0666);

    if (shmd == -1) {
        perror("shm_open (shm_attach)");
        return NULL;
    }

    shm = mmap(NULL, sizeof(shm_model_t), PROT_READ | PROT_WRITE, MAP_SHARED, shmd, 0);
    close(shmd);

    if (shm == MAP_FAILED) {
        perror("mmap (shm_attach)");
        shm_unlink(SHM_NAME);
        return NULL;
    }

    return shm;
}

int shm_detach(shm_model_t *shm) {
    if (shm == NULL) {
        return -1;
    }

    if (munmap(shm, sizeof(shm_model_t)) == -1) {
        perror("munmap");
        return -1;
    }

    return 0;
}

int shm_destroy(shm_model_t *shm) {
    if (shm == NULL) {
        return -1;
    }

    sem_destroy(&shm->mutex);
    shm_detach(shm);

    if (shm_unlink(SHM_NAME) == -1) {
        perror("shm_unlink");
        return -1;
    }

    return 0;
}

bool shm_check_integrity(const shm_model_t *shm) {
    if (shm == NULL) {
        return false;
    }

    if (shm->magic_number == SHM_MAGIC_NUMBER) {
        return true;
    }

    return false;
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



/* -------------------------------------------------------------------------- */
/* API Adapter: implementation of the API functions                      */
/* -------------------------------------------------------------------------- */

/**
 * @brief Récupère les informations d'un bâtiment à une position donnée
 *
 * @details Cette fonction accède à la grille de la ville dans la mémoire partagée
 * et copie les données du bâtiment situé aux coordonnées (x, y).
 *
 * @note L'accès est protégé par le sémaphore principal de la structure shm.
 *
 * @param context Pointeur générique vers la structure shm
 * @param pos Coordonnées (x, y) du bâtiment à consulter
 * @param building Pointeur vers la structure où stocker les informations
 *
 * @return 0 en cas de succès, -1 si erreur (contexte nul ou erreur sémaphore)
 */
static int get_building_at(void *context, position_t pos,
                                building_info_t *building) {
    (void)pos;
    if (!context || !building) return -1;

    shm_model_t *shm = (shm_model_t *)context;
    if (sem_wait(&shm->mutex) != 0) return -1;

    if (pos.x >= 0 && pos.x < 7 && pos.y >= 0 && pos.y < 7) {
        *building = shm->city.cells[pos.x][pos.y].public_info;
    } else {
        sem_post(&shm->mutex);
        return -1;
    }

    sem_post(&shm->mutex);
    return 0;
}

/**
 * @brief Récupère l'état global courant de la simulation
 *
 * @details Lit les informations temporelles (tour, jour, heure) et les indicateurs
 * de statut (simulation active, statistiques) depuis la mémoire partagée.
 * Effectue également la conversion du nombre de tours en temps lisible.
 *
 * @note La lecture est atomique grâce au verrouillage du sémaphore.
 *
 * @param context Pointeur générique vers la structure shm
 * @param state Pointeur vers la structure de destination pour l'état
 *
 * @return 0 en cas de succès, -1 si le contexte est invalide ou corrompu
 */
static int get_simulation_state(void *context, simulation_state_t *state) {
    (void)state;
    shm_model_t *shm = (shm_model_t *)context;
    if (!shm || !state) return -1;
    if (!shm_check_integrity(shm)) return -1;
    sem_wait(&shm->mutex); //Verouille 

    state->current_turn = shm->current_turn;
    state->day=shm->day;
    state->hour=shm->hour;
    state->minute=shm->minute;
    state->is_running = shm->is_running;
    state->network_dissolved = false;
    state->stats=shm->statistics;

    /* Basic time calculation (must be improved) */
    myturn_to_time(state->current_turn, &state->day, &state->hour, &state->minute);
    sem_post(&shm->mutex); //libére
    return 0;
}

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
static int get_total_characters(void *context) {
    if (!context) return -1;

    shm_model_t *shm = (shm_model_t *)context;
    int count = 0;

    if (sem_wait(&shm->mutex) != 0) {
        return -1;
    }

    for (size_t i = 0; i < NB_CHARACTERS; i++) {
        if (shm->characters[i].id > 0 && shm->characters[i].health > 0) {
            count++;
        }
    }

    sem_post(&shm->mutex);

    return count;
}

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
static int get_character_by_id(void *context, uint32_t id,
                                   character_info_t *character) {
    if (!context || !character) return -1;

    shm_model_t *shm = (shm_model_t *)context;

    if (sem_wait(&shm->mutex) != 0) {
        return -1;
    }

    for (size_t i = 0; i < NB_CHARACTERS; i++) {
        if (shm->characters[i].id == id) {
            *character = shm->characters[i];
            sem_post(&shm->mutex);
            return 0;
        }
    }

    sem_post(&shm->mutex);
    return -1;
}


/**
 * @brief Récupère les informations d'un personnage via son index dans le tableau
 *
 * @details Accède directement à l'emplacement spécifié dans le tableau `characters`
 * de la mémoire partagée. Cette fonction est utile pour itérer sur l'ensemble
 * des personnages, quel que soit leur ID.
 *
 * @note Vérifie les bornes du tableau et protège la lecture par sémaphore.
 *
 * @param context Pointeur générique vers la structure shm
 * @param index Index dans le tableau (de 0 à NB_CHARACTERS - 1)
 * @param character Pointeur vers la structure où copier les données
 *
 * @return 0 en cas de succès, -1 si l'index est hors limites ou erreur contexte
 */
static int get_character_by_index(void *context, int index,
                                  character_info_t *character) {
    if (!context || !character) return -1;
    if (index < 0 || index >= NB_CHARACTERS) return -1;

    shm_model_t *shm = context;

    sem_wait(&shm->mutex);

    *character = shm->characters[index];

    sem_post(&shm->mutex);

    return 0;
}

/**
 * @brief A faire
 */
static int get_characters_count_at(void *context, position_t pos) {
    if (!context) return -1;
    shm_model_t *shm = context;
    int count = 0;
    if (sem_wait(&shm->mutex) != 0) {
        return -1;
    }
    for(size_t i=0;i<NB_CHARACTERS;i++){
        if(shm->characters[i].id > 0 && shm->characters[i].health > 0 && 
           shm->characters[i].position.x==pos.x && shm->characters[i].position.y==pos.y){
            count ++;
        }
    }
    sem_post(&shm->mutex);
    return count;
}


/**
 * @brief A faire
 */
static int get_log_count(void *context) {
    if (!context) return -1;
    shm_model_t *shm = context;
    if(sem_wait(&shm->mutex)) return -1;
    log_t log = shm->log;
    size_t log_count = log.log_count;
    sem_post(&shm->mutex);
    return log_count;
}

/**
 * @brief A faire
 */
static int get_log_entry(void *context, int index, log_entry_t *entry) {
    if (!context || !entry) return -1;
    shm_model_t *shm = context;
    if(sem_wait(&shm->mutex)) return -1;
    log_t log = shm->log;
    if(index < log.log_count){
        *entry = log.logs[index];
    }
    else{
        return -1;
    }
    sem_post(&shm->mutex);
    return 0;
}

/**
 * @brief A faire
 */
int add_log_entry_nolock(shm_model_t *shm, event_type_t type, const char *message) {
    if (!shm || !message) return -1;
    
    log_t *log = &shm->log;
    
    /* Always write to head (circular buffer) */
    log_entry_t *entry = &log->logs[log->log_head];
    entry->type = type;
    entry->turn = shm->current_turn; 
    strncpy(entry->message, message, sizeof(entry->message) - 1);
    entry->message[sizeof(entry->message) - 1] = '\0';
    
    log->log_head = (log->log_head + 1) % LOG_CAPACITY;
    
    if (log->log_count < LOG_CAPACITY) {
        log->log_count++;
    }
    
    return 0;
}

int add_log_entry(void *context, event_type_t type, const char *message) {
    if (!context || !message) return -1;
    shm_model_t *shm = context;
    
    if(sem_wait(&shm->mutex)) return -1;
    
    int ret = add_log_entry_nolock(shm, type, message);
    
    sem_post(&shm->mutex);
    return ret;
}

/**
 * @brief Détruit proprement l'API et libère les ressources associées.
 * 
 * Cette fonction effectue plusieurs actions pour assurer un arrêt propre :
 * 1. Si la structure `api` est non nulle :
 *    - Si `api->context` (la mémoire partagée) existe :
 *        - Détruit le sémaphore de la mémoire partagée.
 *        - Détache la mémoire partagée.
 *        - Supprime la mémoire partagée avec `shm_unlink`.
 *    - Libère la mémoire allouée pour la structure `api`.
 * 
 * @param api Pointeur vers la structure `spy_monitor_api` à détruire.
 */
static void destroy(struct spy_monitor_api *api) {
    if (!api) return;

    if (api->context) {
        shm_model_t *shm = (shm_model_t *)api->context;

        sem_destroy(&shm->mutex);
        shm_detach(shm);
        shm_unlink(SHM_NAME);
    }

    mq_unlink(MQ_NAME);

    free(api);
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
    if (!shm) return NULL;

    spy_monitor_api_t *api = malloc(sizeof(*api));
    if (!api) return NULL;

    api->context = shm;
    api->impl_name = "minimal-backend";

    api->get_simulation_state = get_simulation_state;
    api->get_building_at = get_building_at;
    api->get_total_characters = get_total_characters;
    api->get_character_by_index = get_character_by_index;

    api->get_characters_count_at = get_characters_count_at;
    api->get_character_by_id = get_character_by_id;
    api->get_log_count = get_log_count;
    api->get_log_entry = get_log_entry;
    api->add_log_entry = add_log_entry;
    api->destroy = destroy;

    return api;

}