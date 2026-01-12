#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
<<<<<<< HEAD
#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>
#include <time.h>


#include "backend_shm.h"


/**
 * @brief Say f it is night or not ( night between 9pm and 6am)
 *
 *
 * @return true if it's night, false it it's day 
 */

static bool is_night(uint8_t hour){
    bool night = false;
    if ( hour >= 21 || hour < 6){
        night = true;
    }
    return night;
}

/**
 * @brief choose a new valide position
 *
 *
 * @return a new position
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
    if (pos.x < 0 || pos.x > 6 || pos.y < 0 || pos.y > 6) {
        return false; 
    }
    return true;
}

static position_t random_adjacent_position(position_t pos){

    position_t new_pos = pos;
    int r = rand() % 5;
    choose_move(&new_pos,r);
    if ( valide_pos(new_pos)){
        return new_pos;
    }

    return pos;

}




/**
 * @brief make a citizen evolve for a tour
 *
 */
static void citizen_step(shm_model_t *shm, character_info_t *c){
    if (!shm || !c) {
        return;
    }

    //gestion de la nuit, le citoyen dort
    if (is_night(shm->hour)) {
        c->activity = ACTIVITY_RESTING;
        return;
    }

    position_t old_pos = c->position;
    position_t new_pos = random_adjacent_position(old_pos);

    if (new_pos.x != old_pos.x || new_pos.y != old_pos.y) {
        c->position = new_pos;
        c->activity = ACTIVITY_MOVING;
        
        /*char msg[64];
        snprintf(msg, sizeof(msg),
                 "Citizen #%u moved", c->id);*/
       

        /* Activity remains ACTIVITY_MOVING until next update or rendered as such */
        /* If we reset to IDLE immediately, the monitor might miss the state change if it polls between updates but 
           usually activity should reflect "what I am doing this turn". 
           If I moved, I am MOVING. Next turn I might be IDLE. 
           So removing the immediate set to IDLE. */
    } else {
        /* Pas de déplacement */
        c->activity = ACTIVITY_IDLE;
    }

}


/**
 * @brief apply a behavior to all the citizen
 *
 */
static void update_all_citizens(shm_model_t *shm)
{
    if (!shm) return;

    for (int i = 0; i < NB_CHARACTERS; i++) {
        character_info_t *c = &shm->characters[i];

        /* slot vide */
        if (c->id == 0)
            continue;

        /* mort */
        if (c->health_points == 0)
            continue;

        /* pas un citizen */
        if (c->type != CHARACTER_CITIZEN)
            continue;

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

=======
#include <pthread.h>
#include <unistd.h>   
#include <string.h>
#include "backend_shm.h"


typedef character_info_t Citizen;

pthread_mutex_t file_mutex = PTHREAD_MUTEX_INITIALIZER;

void update_citizen(Citizen* c) {
    c->position.x += (rand() % 3) - 1;  
    c->position.y += (rand() % 3) - 1;
    c->activity = (activity_t)(rand() % 12);
}
void* citizen_thread(void* arg) {
    Citizen* c = (Citizen*) arg;

    while (1) {
        update_citizen(c);

        pthread_mutex_lock(&file_mutex);
        FILE* f = fopen("citizens_state.txt", "a");
        if(f) {
            fprintf(f, "id=%u; x=%d; y=%d; activity=%d\n", c->id, c->position.x, c->position.y, c->activity);
            fclose(f);
        }
        pthread_mutex_unlock(&file_mutex);

        sleep(1);
    }
    return NULL;
}
int main() {
    if (!shm_attach()) {
        fprintf(stderr, "SHM not ready yet (stub)\n");
    }
    int num_citizens = 5; 
    pthread_t threads[num_citizens];
    Citizen citizens[num_citizens];

    for(int i=0; i<num_citizens; i++) {
        citizens[i].id = i+1;
        citizens[i].position.x = 0;
        citizens[i].position.y = 0;
        citizens[i].activity=0;
        pthread_create(&threads[i], NULL, citizen_thread, &citizens[i]);
    }

    for(int i=0; i<num_citizens; i++) {
        pthread_join(threads[i], NULL);
    }
    puts("Process stub running.");
    return EXIT_SUCCESS;
}


// int main(int argc, char *argv[]) {
//     if (!shm_attach()) {
//         fprintf(stderr, "SHM not ready yet (stub)\n");
//     }
//     puts("Process stub running.");
//     return EXIT_SUCCESS;
// }
>>>>>>> a82cb33a7c8d885edcf68ed687998541cdb46ff7
