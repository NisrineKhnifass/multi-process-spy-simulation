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

    /* Initialize simulation state */
    sem_wait(&shm->mutex);
    shm->is_running = true;
    shm->current_turn = 0;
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
