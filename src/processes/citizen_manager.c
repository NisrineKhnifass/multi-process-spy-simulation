#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>
#include <time.h>

#include "backend_shm.h"

/**
 * @brief Vérifie si c'est le jour (travail possible)
 */
static bool is_day(uint8_t hour) {
    return (hour >= 8 && hour < 20); // 8h - 20h
}

/**
 * @brief Vérifie si c'est la nuit (repos)
 */
static bool is_night(uint8_t hour){
    return (hour >= 21 || hour < 6);
}

/**
 * @brief Choisit un mouvement aléatoire adjacent
 */
static void choose_move(position_t *pos, int r) {
    switch (r) {
        case 1: pos->x -= 1; break;
        case 2: pos->x += 1; break;
        case 3: pos->y -= 1; break;
        case 4: pos->y += 1; break;
        default: break;
    }
}

static bool valide_pos(position_t pos){
    return (pos.x >= 0 && pos.x <= 6 && pos.y >= 0 && pos.y <= 6);
}

static position_t random_adjacent_position(position_t pos){
    position_t new_pos = pos;
    int r = rand() % 5;
    choose_move(&new_pos,r);
    if (valide_pos(new_pos)){
        return new_pos;
    }
    return pos;
}

/**
 * @brief Met à jour l'activité et la position d'un citoyen
 */
static void citizen_step(shm_model_t *shm, character_info_t *c){
    if (!shm || !c) return;

    if (is_day(shm->hour)) {
        // Déplacement vers le travail
        c->activity = ACTIVITY_WORKING;
        c->position = c->workplace;
    } else if (is_night(shm->hour)) {
        // Repos la nuit
        c->activity = ACTIVITY_RESTING;
        c->position = c->home;
    } else {
        // Déplacement aléatoire dans la journée libre
        position_t old_pos = c->position;
        position_t new_pos = random_adjacent_position(old_pos);

        if (new_pos.x != old_pos.x || new_pos.y != old_pos.y) {
            c->position = new_pos;
            c->activity = ACTIVITY_MOVING;
        } else {
            c->activity = ACTIVITY_IDLE;
        }
    }
}

/**
 * @brief Met à jour tous les citoyens
 */
static void update_all_citizens(shm_model_t *shm)
{
    if (!shm) return;

    for (int i = 0; i < NB_CHARACTERS; i++) {
        character_info_t *c = &shm->characters[i];

        if (c->id == 0) continue;              // slot vide
        if (c->health_points == 0) continue;   // mort
        if (c->type != CHARACTER_CITIZEN) continue;

        citizen_step(shm, c);
    }
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    shm_model_t *shm = shm_attach();
    if (!shm) {
        perror("shm_attach (citizen_manager)");
        return EXIT_FAILURE;
    }

    while (!atomic_load(&shm->shutdown_requested)) {
        sem_wait(&shm->mutex);
        update_all_citizens(shm);
        sem_post(&shm->mutex);

        usleep(100000); /* 100 ms */
    }

    shm_detach(shm);
    return EXIT_SUCCESS;
}
