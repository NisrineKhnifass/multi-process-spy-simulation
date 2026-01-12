#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <mqueue.h>
#include <string.h>
#include "backend_shm.h"
#include "enemy_spy_network.h"

#define MQ_NAME "/mq_spies"
#define MSG_BUFFER_SIZE 256

/* Utility functions */
bool is_night(uint8_t hour){
    return (hour >= 20 || hour < 6);
}

static bool is_working_hours(uint8_t hour){
    return (hour >= 8 && hour < 17);
}

static bool is_shopping_hours(uint8_t hour){
    return (hour >= 17 && hour < 19);
}

static bool is_sleeping_hours(uint8_t hour){
    return (hour >= 23 || hour < 6);
}

static bool valide_pos(position_t pos){
    return (pos.x >= 0 && pos.x < 7 && pos.y >= 0 && pos.y < 7);
}

/* Caesar Cipher (+3) for encryption */
static void caesar_cipher(char *str, int shift) {
    for (int i = 0; str[i] != '\0'; i++) {
        if (str[i] >= 'a' && str[i] <= 'z') {
            str[i] = ((str[i] - 'a' + shift) % 26) + 'a';
        } else if (str[i] >= 'A' && str[i] <= 'Z') {
            str[i] = ((str[i] - 'A' + shift) % 26) + 'A';
        }
    }
}

static void move_to(character_info_t *agent, position_t target){
    agent->activity = ACTIVITY_MOVING;   
    
    int dx = target.x - agent->position.x;
    int dy = target.y - agent->position.y;

    if (dx != 0) {
        agent->position.x += (dx > 0) ? 1 : -1;
    } else if (dy != 0) {
        agent->position.y += (dy > 0) ? 1 : -1;
    }
}

/* Helper to find a random supermarket */
static position_t get_random_supermarket(shm_model_t *shm) {
    position_t candidates[10];
    int count = 0;
    
    for (int x = 0; x < 7; x++) {
        for (int y = 0; y < 7; y++) {
            if (shm->city.cells[x][y].public_info.type == BUILDING_SUPERMARKET) {
                candidates[count].x = x;
                candidates[count].y = y;
                count++;
            }
        }
    }
    
    if (count > 0) {
        return candidates[rand() % count];
    }
    return (position_t){0,0}; // Should not happen given map guarantees
}

static void drop_message(shm_model_t *shm, character_info_t *agent) {
    if (!shm || !agent) return;
    long idx = agent - shm->characters;

    if (!shm->stolen_messages[idx].has_message) return;
    if (shm->mailbox.count >= MAILBOX_CAPACITY) return;

    int slot = shm->mailbox.count;
    snprintf(shm->mailbox.messages[slot], MAILBOX_MSG_MAX_LEN, "%s", shm->stolen_messages[idx].content);
    shm->mailbox.count++;

    shm->stolen_messages[idx].has_message = false;
    shm->stolen_messages[idx].content[0] = '\0';

    agent->activity = ACTIVITY_MAILBOX_DROP;
    agent->rest_turns_needed = 1; 
}

/* Find an adjacent company (distance <= 1 Manhattan) */
internal_building_t* get_nearby_company(shm_model_t *shm, position_t pos) {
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

static position_t random_adjacent_position(position_t pos){
    position_t new_pos = pos;
    int r = rand() % 5;
    switch (r) {
        case 1: new_pos.x -= 1; break;
        case 2: new_pos.x += 1; break;
        case 3: new_pos.y -= 1; break;
        case 4: new_pos.y += 1; break;
        default: break;
    }
    if (valide_pos(new_pos)) return new_pos;
    return pos;
}

static mqd_t open_message_queue(){
    struct mq_attr attr;
    mqd_t mq;
    attr.mq_flags = 0;
    attr.mq_curmsgs = 0;
    attr.mq_maxmsg = 10;
    attr.mq_msgsize = MSG_BUFFER_SIZE;
    mq = mq_open(MQ_NAME, O_WRONLY, 0644, &attr);
    return mq;
}





/* Attempt to steal information from a company */
static bool try_steal_information(shm_model_t *shm, character_info_t *agent) {
    long idx = agent - shm->characters;
    internal_building_t *company = get_nearby_company(shm, agent->position);
       
    if (!company) return false;


    /* Check cooldown (48h = 288 turns) */
    if (shm->current_turn - company->last_robbed_turn < 288) {
        return false;
    }

    if (agent->health_points < 2) return false;

    /* Move to company if not on it */
    if (agent->position.x != company->public_info.pos.x || 
        agent->position.y != company->public_info.pos.y) {
        move_to(agent, company->public_info.pos);
        return true; 
    }

    /* We are ON the company. Attempt theft. */
    
    /* 20% Chance of Failure */
    if ((rand() % 100) < 20) {
        /* Failure! */
        agent->health_points = (agent->health_points > 2) ? agent->health_points - 2 : 0;
        
        shm->statistics.failed_thefts++; /* Increment stats */

        char log_msg[64];
        snprintf(log_msg, 64, "Spy %d failed theft at %s", agent->id, company->public_info.name);
        add_log_entry_nolock(shm, EVENT_WARNING, log_msg);

        /* Flee or just recover? Rules say "Effraction échouée : coûte 2 PV". */
        agent->activity = ACTIVITY_FLEEING;
        /* Move randomly away */
        agent->position = random_adjacent_position(agent->position);
        return true; /* Action consumed */
    }

    /* Success path */
    agent->activity = ACTIVITY_STEALING;
    shm->characters[idx].rest_turns_needed = 4;
    
    shm->statistics.successful_thefts++; /* Increment stats */
    
    char log_msg[64];
    snprintf(log_msg, 64, "Spy %d stole intel from %s", agent->id, company->public_info.name);
    add_log_entry_nolock(shm, EVENT_INFO, log_msg);

    /* Apply cost 1 HP */
    if (agent->health_points > 0) agent->health_points--;

    information_importance_t importance = INFO_VERY_LOW;
    
    if (company->intelligence.nb_crucial > 0) {
        importance = INFO_CRUCIAL;
        company->intelligence.nb_crucial--;
    } else if (company->intelligence.nb_strong > 0) {
        importance = INFO_STRONG;
        company->intelligence.nb_strong--;
    } else if (company->intelligence.nb_medium > 0) {
        importance = INFO_MEDIUM;
        company->intelligence.nb_medium--;
    } else if (company->intelligence.nb_low > 0) {
        importance = INFO_LOW;
        company->intelligence.nb_low--;
    } else if (company->intelligence.nb_very_low > 0) {
        importance = INFO_VERY_LOW;
        company->intelligence.nb_very_low--;
    } else {
        return false; /* Empty */
    }

    /* Prepare loot */
    shm->stolen_messages[idx].has_message = true;
    shm->stolen_messages[idx].importance = importance;
    snprintf(shm->stolen_messages[idx].content, MAILBOX_MSG_MAX_LEN, 
             "Intel from %s (Imp: %d) at Turn %d", 
             company->public_info.name, importance, shm->current_turn);
    
    company->last_robbed_turn = shm->current_turn;
    
    return true;
}

/* Find nearest company that is NOT in cooldown */
static position_t find_nearest_robable_company(shm_model_t *shm, position_t pos) {
    position_t best_pos = {-1, -1};
    int min_dist = 1000;

    for (int x = 0; x < 7; x++) {
        for (int y = 0; y < 7; y++) {
            internal_building_t *b = &shm->city.cells[x][y];
            if (b->public_info.type == BUILDING_COMPANY) {
                
                /* SKIP if in cooldown */
                if (shm->current_turn - b->last_robbed_turn < 288) {
                    continue;
                }

                int dist = abs(x - pos.x) + abs(y - pos.y);
                if (dist < min_dist) {
                    min_dist = dist;
                    best_pos.x = x;
                    best_pos.y = y;
                }
            }
        }
    }
    return best_pos;
}

/* ========================================================================= */
/*                       SPY AGENT LOGIC (Source Agents)                     */
/* ========================================================================= */

static void handle_spy_agent(shm_model_t *shm, character_info_t *agent) {
    if (!shm || !agent) return;
    long idx = agent - shm->characters;

    if(shm->characters[idx].rest_turns_needed > 0){
        shm->characters[idx].rest_turns_needed--;
        return;
    }

    /* 1. Do I have stolen info? -> Go to Mailbox */
    if (shm->stolen_messages[idx].has_message) {
        if (agent->position.x == shm->mailbox.position.x && 
            agent->position.y == shm->mailbox.position.y) {
            drop_message(shm, agent);
        } else {
            move_to(agent, shm->mailbox.position);
        }
        return;
    }
    
    /* 2. Priority: Stay Alive (Recover HP if low) */
    if (agent->position.x == agent->home.x && agent->position.y == agent->home.y && 
        agent->health_points < 10 && agent->activity == ACTIVITY_RESTING) {
        agent->health_points++;
        return; /* Spent turn resting */
    }

    /* 3. Night Time Mission: Scouting or Stealing */
    if (is_night(shm->hour)) {
        internal_building_t *target = get_nearby_company(shm, agent->position);
        
        if (target && (shm->current_turn - target->last_robbed_turn >= 288)) {
            
            if (agent->activity != ACTIVITY_SCOUTING && agent->activity != ACTIVITY_STEALING) {
                 agent->activity = ACTIVITY_SCOUTING;
                 agent->rest_turns_needed = 2;
                 return;
            }
            
            if (try_steal_information(shm, agent)) {
                return;
            }
        } else if (!target) {
            /* If it's night and no company is nearby, MOVE to the nearest VALID one! */
            position_t best = find_nearest_robable_company(shm, agent->position);
            if (valide_pos(best)) {
                move_to(agent, best);
                return;
            } else {
                 /* No robable company found (all in cooldown?), wander randomly */
            }
        }
    }

    /* 4. Citizen Cover Identity (Daytime or no mission) */
    
    /* SLEEPING HOURS: Go Home */
    if (is_sleeping_hours(shm->hour)) {
        if (agent->position.x == agent->home.x && agent->position.y == agent->home.y) {
            agent->activity = ACTIVITY_RESTING; 
             if (agent->health_points < 10) agent->health_points++;
        } else {
            move_to(agent, agent->home);
        }
        return;
    }

    /* WORK HOURS: Go to Workplace */
    if (is_working_hours(shm->hour)) {
        if (agent->position.x == agent->workplace.x && agent->position.y == agent->workplace.y) {
            agent->activity = ACTIVITY_WORKING;
        } else {
            move_to(agent, agent->workplace);
        }
        return;
    }

    /* SHOPPING HOURS: Go to Supermarket */
    if (is_shopping_hours(shm->hour)) {
        internal_building_t *b = &shm->city.cells[agent->position.x][agent->position.y];
        if (b->public_info.type == BUILDING_SUPERMARKET) {
            agent->activity = ACTIVITY_SHOPPING;
        } else {
             position_t shop = get_random_supermarket(shm);
             move_to(agent, shop);
        }
        return;
    }

    /* FREE TIME: Random movement */
    position_t old = agent->position;
    position_t newp = random_adjacent_position(old);

    if (newp.x != old.x || newp.y != old.y) {
        agent->position = newp;
        agent->activity = ACTIVITY_MOVING;
    } else {
        agent->activity = ACTIVITY_IDLE;
    }
}

/* ========================================================================= */
/*                       CASE OFFICER LOGIC                                  */
/* ========================================================================= */

static void handle_case_officer(shm_model_t *shm, character_info_t *officer, mqd_t mq) {
    if (!shm || !officer) return;
    long idx = officer - shm->characters;

    if(shm->characters[idx].rest_turns_needed > 0){
        shm->characters[idx].rest_turns_needed--;
        return;
    }

    /* Priority 1: Check Mailbox if capacity >= 2 */
    if (shm->mailbox.count >= 2 && officer->activity != ACTIVITY_MAILBOX_COLLECT && officer->activity != ACTIVITY_WORKING) {
         if (officer->position.x != shm->mailbox.position.x || 
             officer->position.y != shm->mailbox.position.y) {
             move_to(officer, shm->mailbox.position);
             return; 
         }
         
         /* At mailbox: Collect */
         officer->activity = ACTIVITY_MAILBOX_COLLECT;
         officer->rest_turns_needed = 1; 
         
         int collected = shm->mailbox.count;
         shm->stolen_messages[idx].importance = collected;
         shm->stolen_messages[idx].has_message = true;
         snprintf(shm->stolen_messages[idx].content, MAILBOX_MSG_MAX_LEN, "Batch of %d msgs", collected);
         
         shm->mailbox.count = 0;
         
         return; 
    }

    /* Has gathered intelligence -> Go Home to Process */
    if (shm->stolen_messages[idx].has_message) {
        if (officer->position.x == officer->home.x && officer->position.y == officer->home.y) {
            /* At home: Process */
            int msg_count = shm->stolen_messages[idx].importance;
            
            if (officer->activity != ACTIVITY_WORKING) { 
                officer->activity = ACTIVITY_WORKING; 
                officer->rest_turns_needed = 2; // Process 1 message
                
                char buffer[MSG_BUFFER_SIZE];
                snprintf(buffer, MSG_BUFFER_SIZE, "Intel Report %d", msg_count);
                caesar_cipher(buffer, 3);
                
                mq_send(mq, buffer, strlen(buffer), 0);
                shm->statistics.messages_sent++;
                shm->stolen_messages[idx].importance--;
                if (shm->stolen_messages[idx].importance <= 0) {
                    shm->stolen_messages[idx].has_message = false; // Done
                }
            }
        } else {
            move_to(officer, officer->home);
        }
        return;
    }

    /* Normal Schedule (Citizen) */
    
    /* SLEEP */
    if (is_sleeping_hours(shm->hour)) {
        if (officer->position.x == officer->home.x && officer->position.y == officer->home.y) {
            officer->activity = ACTIVITY_RESTING;
        } else {
            move_to(officer, officer->home);
        }
        return;
    }
    
    /* WORK */
    if (is_working_hours(shm->hour)) {
        if (officer->position.x == officer->workplace.x && officer->position.y == officer->workplace.y) {
            officer->activity = ACTIVITY_WORKING;
        } else {
            move_to(officer, officer->workplace);
        }
        return;
    }

    /* SHOP */
    if (is_shopping_hours(shm->hour)) {
        internal_building_t *b = &shm->city.cells[officer->position.x][officer->position.y];
        if (b->public_info.type == BUILDING_SUPERMARKET) {
            officer->activity = ACTIVITY_SHOPPING;
        } else {
             position_t shop = get_random_supermarket(shm);
             move_to(officer, shop);
        }
        return;
    }

    /* Idle/Random */
    position_t old = officer->position;
    position_t newp = random_adjacent_position(old);
    
    if (newp.x != old.x || newp.y != old.y) {
        officer->position = newp;
        officer->activity = ACTIVITY_MOVING;
    } else {
        officer->activity = ACTIVITY_IDLE;
    }
}

/* ========================================================================= */
/*                       MAIN LOOP & DISPATCHER                              */
/* ========================================================================= */

static void update_all_spies(shm_model_t *shm, mqd_t mq)
{
    for (int i = 0; i < NB_CHARACTERS; i++) {
        character_info_t *c = &shm->characters[i];

        if (c->id == 0) continue; 
        if (c->health_points == 0) continue; /* Dead */

        switch (c->type) {
            case CHARACTER_SPY_AGENT:
            case CHARACTER_SPY_AGENT_LICENSE_TO_KILL:
                handle_spy_agent(shm, c);
                break;
            case CHARACTER_CASE_OFFICER:
                handle_case_officer(shm, c, mq);
                break;
            default:
                break;
        }
    }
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
    }
    
    srand(time(NULL) ^ getpid());

    while (!atomic_load(&shm->shutdown_requested)) {
        
        sem_wait(&shm->mutex);
        update_all_spies(shm, mq);
        sem_post(&shm->mutex);

        usleep(100000); 
    }

    if (mq != (mqd_t)-1) mq_close(mq);
    shm_detach(shm);
    return EXIT_SUCCESS;
}
