#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <stdbool.h>
#include <string.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <sys/stat.h>
#include "backend_shm.h"
#include "enemy_spy_network.h"


#define NB_CITIZENS 127
#define NB_SPIES 1         
#define SPY_START_INDEX NB_CITIZENS


static volatile sig_atomic_t g_running = 1;

bool is_night(uint8_t hour){
    return (hour >= 20 || hour < 6);
}

internal_building_t* get_nearby_company(shm_model_t *shm, position_t pos){
    if (!shm) return NULL;
    
    int dx[] = {0, 0, 0, 1, -1};
    int dy[] = {0, -1, 1, 0, 0};

    for (int i = 0; i < 5; i++) {
        int nx = pos.x + dx[i];
        int ny = pos.y + dy[i];

        if (nx >= 0 && nx < 7 && ny >= 0 && ny < 7) {
            internal_building_t *b = &shm->city.cells[nx][ny];
            if (b->public_info.type == BUILDING_COMPANY) {
                return b;
            }
        }
    }
    return NULL;
}

static void handle_sigint(int sig) {
    (void)sig;
    g_running = 0;
}

static void update_time(shm_model_t *shm) {
    uint32_t total_minutes = shm->current_turn * 10;
    shm->day = (uint8_t)(total_minutes / (24 * 60));
    uint32_t remaining = total_minutes % (24 * 60);
    shm->hour = (uint8_t)(remaining / 60);
    shm->minute = (uint8_t)(remaining % 60);
}
static void update_suspicion(shm_model_t *shm, character_info_t *agent) {
    if (!shm || !agent) return;

    bool alert = false;

    if (is_night(shm->hour) && agent->activity == ACTIVITY_MOVING) {
        alert = true;
    }

    if (!is_night(shm->hour)) {
        internal_building_t *b = get_nearby_company(shm, agent->position);
        if (b) {
            agent->turns_immobile++;
            if (agent->turns_immobile >= 6) alert = true;
        } else {
            agent->turns_immobile = 0;
        }
    } else {
        agent->turns_immobile = 0;
    }

    if (alert) agent->suspicion_alerts++;

    suspicion_level_t old = agent->suspicion;
    if (agent->suspicion_alerts == 1) agent->suspicion = SUSPICION_WATCHED;
    if (agent->suspicion_alerts == 2) agent->suspicion = SUSPICION_STRONGLY_SUSPECTED;
    if (agent->suspicion_alerts >= 3) agent->suspicion = SUSPICION_CONFIRMED_ENEMY;

    if (agent->suspicion != old) {
        char msg[64];
        snprintf(msg, sizeof(msg), "Agent #%d suspicion level changed to %d", agent->id, agent->suspicion);
        add_log_entry_nolock(shm, EVENT_DETECTION, msg);
    }
}



/* Fonction pour définir une case vide */
static void init_empty_cell(internal_building_t *cell, int r, int c) {
    memset(cell, 0, sizeof(internal_building_t));
    cell->public_info.type = BUILDING_NONE;
    cell->public_info.pos.x = r;
    cell->public_info.pos.y = c;
    cell->public_info.capacity = 0;
}

/* Fonction pour configurer une entreprise */
static void init_company(internal_building_t *cell, int r, int c, const char* name) {
    memset(cell, 0, sizeof(internal_building_t));
    cell->public_info.type = BUILDING_COMPANY;
    cell->public_info.pos.x = r;
    cell->public_info.pos.y = c;
    cell->public_info.capacity = 50;
    strncpy(cell->public_info.name, name, sizeof(cell->public_info.name) - 1);
    cell->last_robbed_turn = -1000; /* Enables immediate robbery */

    int employees = (rand() % 36) + 5; 
    cell->public_info.num_employees = employees;

    if (employees > 30) {
        cell->intelligence.nb_crucial = 2;
        cell->intelligence.nb_strong = 5;
        cell->intelligence.nb_medium = 12;
        cell->intelligence.nb_low = 20;
        cell->intelligence.nb_very_low = 30;
    } else if (employees > 20) { 
        cell->intelligence.nb_crucial = 0;
        cell->intelligence.nb_strong = 1;
        cell->intelligence.nb_medium = 12;
        cell->intelligence.nb_low = 20;
        cell->intelligence.nb_very_low = 30;
    } else if (employees > 10) { 
        cell->intelligence.nb_crucial = 0;
        cell->intelligence.nb_strong = 0;
        cell->intelligence.nb_medium = 7;
        cell->intelligence.nb_low = 20;
        cell->intelligence.nb_very_low = 30;
    } else { 
        cell->intelligence.nb_crucial = 0;
        cell->intelligence.nb_strong = 0;
        cell->intelligence.nb_medium = 0;
        cell->intelligence.nb_low = 11;
        cell->intelligence.nb_very_low = 17;
    }
}

/* Fonction pour les autres bâtiments */
static void init_building(internal_building_t *cell, int r, int c, building_type_t type, int cap, const char* name) {
    memset(cell, 0, sizeof(internal_building_t));
    cell->public_info.type = type;
    cell->public_info.pos.x = r;
    cell->public_info.pos.y = c;
    cell->public_info.capacity = cap;
    strncpy(cell->public_info.name, name, sizeof(cell->public_info.name) - 1);
}

/* Fonction principale d'initialisation de la ville */
void init_city_map(shm_model_t *shm) {
    for(int r=0; r<7; r++) {
        for(int c=0; c<7; c++) {
            init_empty_cell(&shm->city.cells[r][c], r, c);
        }
    }

    init_company(&shm->city.cells[1][0], 1, 0, "Company A");
    init_company(&shm->city.cells[3][0], 3, 0, "Company B");
    init_company(&shm->city.cells[6][0], 6, 0, "Company C");

    init_building(&shm->city.cells[0][1], 0, 1, BUILDING_RESIDENTIAL, 15, "Residence 1");
    init_building(&shm->city.cells[2][1], 2, 1, BUILDING_SUPERMARKET, 30, "SuperMarket 1");
    init_building(&shm->city.cells[5][1], 5, 1, BUILDING_RESIDENTIAL, 15, "Residence 2");

    init_building(&shm->city.cells[1][2], 1, 2, BUILDING_RESIDENTIAL, 15, "Residence 3");
    init_building(&shm->city.cells[3][2], 3, 2, BUILDING_RESIDENTIAL, 15, "Residence 4");
    init_building(&shm->city.cells[6][2], 6, 2, BUILDING_RESIDENTIAL, 15, "Residence 5");

    init_building(&shm->city.cells[3][3], 3, 3, BUILDING_CITY_HALL, 20, "City Hall");
    init_company(&shm->city.cells[4][3], 4, 3, "Company D");

    init_building(&shm->city.cells[1][4], 1, 4, BUILDING_RESIDENTIAL, 15, "Residence 6");
    init_company(&shm->city.cells[2][4], 2, 4, "Company E");
    init_building(&shm->city.cells[3][4], 3, 4, BUILDING_SUPERMARKET, 30, "SuperMarket 2");
    init_building(&shm->city.cells[6][4], 6, 4, BUILDING_RESIDENTIAL, 15, "Residence 7");

    init_company(&shm->city.cells[2][5], 2, 5, "Company F");
    init_building(&shm->city.cells[4][5], 4, 5, BUILDING_RESIDENTIAL, 15, "Residence 8");
    init_company(&shm->city.cells[6][5], 6, 5, "Company G");

    init_building(&shm->city.cells[0][6], 0, 6, BUILDING_RESIDENTIAL, 15, "Residence 9");
    init_company(&shm->city.cells[1][6], 1, 6, "Company H");
    init_building(&shm->city.cells[4][6], 4, 6, BUILDING_RESIDENTIAL, 15, "Residence 10");
    init_building(&shm->city.cells[6][6], 6, 6, BUILDING_RESIDENTIAL, 15, "Residence 11");
}



int main(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sigaction(SIGINT, &sa, NULL);

    printf("Creating shared memory...\n");
    shm_unlink(SHM_NAME); // Ensure previous run is cleaned up
    shm_model_t *shm = shm_create();
    if (!shm) {
        fprintf(stderr, "Failed to create shared memory\n");
        return EXIT_FAILURE;
    }

    srand(time(NULL));

    /* Initialize simulation state */
    sem_wait(&shm->mutex);
    shm->is_running = true;
    shm->current_turn = 0;

    printf("Initializing city map...\n");
    init_city_map(shm);

    /* initialisation de quelque citoyens */
    
    for (int i = 0; i < NB_CITIZENS; i++) {
        shm->characters[i].id = i + 1;
        shm->characters[i].type = CHARACTER_CITIZEN;
        shm->characters[i].health_points = 10;
        shm->characters[i].health = HEALTH_HEALTHY;
        shm->characters[i].position.x = rand() % 7;
        shm->characters[i].position.y = rand() % 7;
        shm->characters[i].activity = ACTIVITY_IDLE;
    }

    /*initialisation d'un espion*/
    int current_index = SPY_START_INDEX;
   
    for (int i = 0; i < NB_SPIES; i++) {
        character_info_t *s = &shm->characters[current_index];

        s->id = 100 + i;   /* IDs espions distincts */
        s->type = CHARACTER_SPY_AGENT;
        s->health_points = 10;
        s->health = HEALTH_HEALTHY;
        s->activity = ACTIVITY_IDLE;

        s->position.x = rand() % 7;
        s->position.y = rand() % 7;
        s->home = s->position; /* Simplify home assignment for now */
        current_index++;
    }

    /* Initialisation de l'Officier Traitant */
    character_info_t *officer = &shm->characters[current_index];
    officer->id = 200;
    officer->type = CHARACTER_CASE_OFFICER;
    officer->health_points = 10;
    officer->health = HEALTH_HEALTHY;
    officer->activity = ACTIVITY_IDLE;
    officer->position.x = rand() % 7;
    officer->position.y = rand() % 7;
    officer->home = officer->position;
    officer->workplace = (position_t){3, 3}; // City Hall by default or similar
    current_index++;


    //forcer l'heure a midi
    shm->hour = 12;
    shm->minute = 0;



    update_time(shm);
    sem_post(&shm->mutex);

    printf("Simulation running. Press Ctrl+C to stop.\n");

    while (g_running) {
        if (atomic_load(&shm->shutdown_requested)) {
            break;
        }

        sem_wait(&shm->mutex);
        
        shm->current_turn++;
        update_time(shm);

        for (int i = 0; i < NB_CITIZENS + NB_SPIES; i++) {
            character_info_t *c = &shm->characters[i];
            if (c->health_points == 0) continue; // mort → rien faire

            int dx = (rand() % 3) - 1; // -1,0,1
            int dy = (rand() % 3) - 1;
            int nx = c->position.x + dx;
            int ny = c->position.y + dy;
            if (nx >= 0 && nx < 7) c->position.x = nx;
            if (ny >= 0 && ny < 7) c->position.y = ny;

            c->activity = (dx != 0 || dy != 0) ? ACTIVITY_MOVING : ACTIVITY_IDLE;

            update_suspicion(shm, c);
        }

        for (int i = SPY_START_INDEX; i < SPY_START_INDEX + NB_SPIES; i++) {
            character_info_t *spy = &shm->characters[i];
            int idx = spy->id % 100; 
            if (shm->stolen_messages[idx].has_message) {
            } else {
                shm->stolen_messages[idx].has_message = true;
                add_log_entry_nolock(shm, EVENT_DETECTION, "Spy stole new info");
            }
        }

        character_info_t *officer = &shm->characters[SPY_START_INDEX + NB_SPIES];
        for (int i = SPY_START_INDEX; i < SPY_START_INDEX + NB_SPIES; i++) {
            character_info_t *spy = &shm->characters[i];
            if (spy->suspicion == SUSPICION_CONFIRMED_ENEMY &&
                spy->position.x == officer->position.x &&
                spy->position.y == officer->position.y) {
                spy->health_points = 0;
                add_log_entry_nolock(shm, EVENT_COMBAT, "Enemy neutralized");
            }
        }

        sem_post(&shm->mutex);

        struct timespec ts = { .tv_sec = 0, .tv_nsec = 100000000 };
        nanosleep(&ts, NULL);
    }



    printf("\nStopping simulation...\n");
    
    sem_wait(&shm->mutex);
    shm->is_running = false;
    sem_post(&shm->mutex);

    shm_destroy(shm);
    printf("Shared memory destroyed.\n");

    return EXIT_SUCCESS;
}