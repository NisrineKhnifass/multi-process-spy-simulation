/**
 * @file shm_demo_writer.c
 * @brief Demonstration writer that initializes and updates the shared memory
 *        with a slightly richer set of data, so that the monitor can display
 *        something meaningful during early testing.
 *
 * Build (Linux):
 *   gcc -std=c11 -O2 -Wall -Wextra shm_demo_writer.c backend_shm_example.c -o shm_demo_writer -pthread -lrt
 *
 * Build (macOS):
 *   clang -std=c11 -O2 -Wall -Wextra shm_demo_writer.c backend_shm_example.c -o shm_demo_writer -pthread
 */
#define _DEFAULT_SOURCE
#include "backend_shm_example.h"
#include "spy_monitor_api.h"  /* for turn_to_time(), simulation_stats_t */
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <string.h>

static volatile sig_atomic_t g_run = 1;

static void on_sigint(int sig) {
    (void)sig;
    g_run = 0;
}

static void install_sigint_handler(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART; /* restart interrupted syscalls when possible */

    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction");
        /* Continue without handler if it fails */
    }
}

/* Fake random activity */
static void simulate_fake_activity(shm_model_t *shm) {
    uint32_t t = shm->current_turn;

    if (t % 47  == 0) {
        shm->stats.detections++;
    }
    if (t % 111 == 0) {
        shm->stats.successful_thefts++;
    }
}

int main(void) {
    install_sigint_handler();

    printf("[demo-writer] Creating SHM '%s'...\n", SHM_NAME);
    shm_model_t *shm = shm_create();
    if (!shm) {
        fprintf(stderr, "[demo-writer] Failed to create shared memory\n");
        return EXIT_FAILURE;
    }

    shm->is_running = true;
    memset(&shm->stats, 0, sizeof(shm->stats));

    printf("[demo-writer] SHM initialized - starting updates (Ctrl+C to stop)...\n");

    while (g_run) {
        shm->current_turn++;

        uint8_t d, h, m;
        turn_to_time(shm->current_turn, &d, &h, &m);
        shm->day    = d;
        shm->hour   = h;
        shm->minute = m;

        simulate_fake_activity(shm);

        usleep(100000); /* 0.1 s */

        if (shm->current_turn >= 1000) {
            shm->is_running = false;
            printf("[demo-writer] End condition reached - stopping.\n");
            break;
        }
    }

    printf("[demo-writer] Detaching (not destroying) SHM.\n");
    printf("              Run the monitor in another terminal.\n");
    printf("              Cleanup later with: shm_unlink %s\n", SHM_NAME);

    shm_detach(shm);
    return EXIT_SUCCESS;
}
