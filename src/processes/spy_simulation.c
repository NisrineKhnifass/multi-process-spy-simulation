#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <stdbool.h>
#include <string.h>
#include "backend_shm.h"

static volatile sig_atomic_t g_running = 1;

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

int main(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sigaction(SIGINT, &sa, NULL);

    printf("Creating shared memory...\n");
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

    update_time(shm);
    sem_post(&shm->mutex);

    printf("Simulation running. Press Ctrl+C to stop.\n");

    while (g_running) {
        sem_wait(&shm->mutex);
        shm->current_turn++;
        update_time(shm);
        sem_post(&shm->mutex);

        struct timespec ts = { .tv_sec = 0, .tv_nsec = 100000000 };
        nanosleep(&ts, NULL); // 100ms per turn
    }

    printf("\nStopping simulation...\n");
    
    sem_wait(&shm->mutex);
    shm->is_running = false;
    sem_post(&shm->mutex);

    shm_destroy(shm);
    printf("Shared memory destroyed.\n");

    return EXIT_SUCCESS;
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