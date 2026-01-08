#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include "backend_shm.h"
#define MQ_NAME "/mq_spies"
#define MSG_BUFFER_SIZE 256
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

static void spy_step(shm_model_t *shm, character_info_t *s)
{
    if (!shm || !s) return;

    /* nuit */
    if (is_night(shm->hour) && rand() % 20 == 0) {
        shm->statistics.successful_thefts++;

        shm->log.logs[shm->log.log_head].type = EVENT_THEFT;
        snprintf(
            shm->log.logs[shm->log.log_head].message,
            MAX_MESSAGE_LENGTH,
            "Spy %u stole information",
            s->id
        );
        shm->log.log_head = (shm->log.log_head + 1) % LOG_CAPACITY;
        if (shm->log.log_count < LOG_CAPACITY)
            shm->log.log_count++;
    }

    position_t old = s->position;
    position_t newp = random_adjacent_position(old);

    if (newp.x != old.x || newp.y != old.y) {
        s->position = newp;
        s->activity = ACTIVITY_MOVING;
    } else {
        s->activity = ACTIVITY_IDLE;
    }
}

static void update_all_spies(shm_model_t *shm)
{
    for (int i = 0; i < NB_CHARACTERS; i++) {
        character_info_t *c = &shm->characters[i];

        if (c->id == 0) continue;
        if (c->health_points == 0) continue;
        if (c->type != CHARACTER_SPY_AGENT) continue;

        spy_step(shm, c);
    }
}

mqd_t open_message_queue(){
    struct mq_attr attr;
    mqd_t mq;
    attr.mq_flags = 0;
    attr.mq_curmsgs = 0;
    attr.mq_maxmsg = 10;
    attr.mq_msgsize = MSG_BUFFER_SIZE;
    mq = mq_open(MQ_NAME, O_WRONLY, 0644, &attr);

    return mq 
}

int main(void)
{
    shm_model_t *shm = shm_attach();
    if (!shm) {
        perror("shm_attach spy");
        return EXIT_FAILURE;
    }

    
    mqd_t mq = open_message_queue();
    
    if (mq == (mqd_t)-1) {
        perror("mq_open");
        return EXIT_FAILURE;
    }
    
    char buffer[MSG_BUFFER_SIZE +1];
    srand(time(NULL) ^ getpid());

    while (!atomic_load(&shm->shutdown_requested)) {
        sem_wait(&shm->mutex);
        update_all_spies(shm);
        sem_post(&shm->mutex);

        usleep(100000);
    }

    shm_detach(shm);
    return EXIT_SUCCESS;
}
