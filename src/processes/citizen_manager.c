#include <stdio.h>
#include <stdlib.h>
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
