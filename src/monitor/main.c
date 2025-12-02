/**
 * @file monitor.c
 * @brief Main program of the Ncurses monitor (UI-only, SHM-agnostic)
 *
 * This program loads a backend-provided spy_monitor_api_t and displays the
 * simulation state in real time using Ncurses. It does NOT access shared
 * memory or POSIX primitives directly.
 *
 * Build (example):
 *   gcc -o monitor monitor.c spy_monitor.c spy_monitor_api.c \
 *       my_monitor_api.c -lncurses -lpthread
 *
 * Usage:
 *   ./monitor [options]
 *
 * Options:
 *   -h, --help              Display help
 *   -r, --refresh RATE      Refresh rate in ms (default: 100)
 *   -m, --show-mailbox      Reveal the mailbox position
 *   -g, --no-grid           Disable grid display
 *   -b, --no-healthbars     Disable health bars
 */
#define _DEFAULT_SOURCE
#include "spy_monitor.h"
#include "spy_monitor_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <getopt.h>
#include <stdarg.h>

/* ========================================================================== */
/*                           BACKEND FACTORY (EXTERN)                         */
/* ========================================================================== */
/*
 * Provided by the student's backend. It must return an initialized
 * spy_monitor_api_t with all function pointers set and context bound.
 */
extern spy_monitor_api_t *monitor_backend_create_api_from_shm(void);

/* ========================================================================== */
/*                              GLOBAL VARIABLES                              */
/* ========================================================================== */

static spy_monitor_t     *g_monitor     = NULL;   /* owns g_api */
static spy_monitor_api_t *g_api         = NULL;   /* owned by g_monitor */
static volatile sig_atomic_t g_should_exit = 0;

/* ========================================================================== */
/*                              SIGNAL HANDLING                               */
/* ========================================================================== */

static void signal_handler(int signum) {
    (void)signum;
    g_should_exit = 1;
    if (g_monitor) {
        g_monitor->is_running = false; /* Ask UI loop to stop */
    }
}

static void setup_signal_handlers(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}

/* ========================================================================== */
/*                                   CLEANUP                                  */
/* ========================================================================== */

static void cleanup(void) {
    if (g_monitor) {
        /* spy_monitor_destroy() will call api->destroy(api) if provided */
        spy_monitor_destroy(g_monitor);
        g_monitor = NULL;
        g_api = NULL; /* ownership released by monitor */
    }
}

static void cleanup_on_exit(void) {
    cleanup();
}

/* ========================================================================== */
/*                            ARGUMENT PARSING                                */
/* ========================================================================== */

static void print_usage(const char *program_name) {
    printf("Usage: %s [options]\n\n", program_name);
    printf("Options:\n");
    printf("  -h, --help              Show this help\n");
    printf("  -r, --refresh RATE      Refresh rate in ms (default: 100)\n");
    printf("  -m, --show-mailbox      Reveal the mailbox position\n");
    printf("  -g, --no-grid           Disable grid display\n");
    printf("  -b, --no-healthbars     Disable health bars\n");
    printf("\n");
    printf("Controls:\n");
    printf("  Q           Quit\n");
    printf("  P           Pause/Resume\n");
    printf("  G           Toggle grid\n");
    printf("  M           Reveal/Hide the mailbox\n");
    printf("  H           Show/Hide health bars\n");
    printf("  ↑/↓         Scroll logs\n");
    printf("  0-9         Select a character\n");
    printf("\n");
    printf("Symbols:\n");
    printf("  [H] City Hall    <C> Company    {S} Supermarket\n");
    printf("  (R) Residential   c   Citizen    s   Spy agent\n");
    printf("   S  Agent (license)  O  Case officer   X  Counter-intel officer\n");
    printf("\n");
}

static int parse_arguments(int argc, char *argv[], monitor_config_t *config) {
    static struct option long_options[] = {
        {"help",          no_argument,       0, 'h'},
        {"refresh",       required_argument, 0, 'r'},
        {"show-mailbox",  no_argument,       0, 'm'},
        {"no-grid",       no_argument,       0, 'g'},
        {"no-healthbars", no_argument,       0, 'b'},
        {0, 0, 0, 0}
    };

    int opt, option_index = 0;

    while ((opt = getopt_long(argc, argv, "hr:mgb", long_options, &option_index)) != -1) {
        switch (opt) {
            case 'h':
                print_usage(argv[0]);
                return 1;

            case 'r': {
                int rate = atoi(optarg);
                if (rate < 10 || rate > 10000) {
                    fprintf(stderr, "Error: Invalid refresh rate: %d\n", rate);
                    fprintf(stderr, "Must be between 10 and 10000 ms\n");
                    return -1;
                }
                config->refresh_rate_ms = (uint32_t)rate;
                break;
            }

            case 'm':
                config->show_mailbox = true;
                break;

            case 'g':
                config->show_grid = false;
                break;

            case 'b':
                config->show_health_bars = false;
                break;

            default:
                print_usage(argv[0]);
                return -1;
        }
    }

    return 0;
}

/* ========================================================================== */
/*                                   MAIN                                     */
/* ========================================================================== */

int main(int argc, char *argv[]) {
    int ret = 0;

    /* Default configuration */
    monitor_config_t config = {
        .show_grid = true,
        .show_character_ids = false,
        .show_health_bars = true,
        .auto_scroll_logs = true,
        .highlight_suspects = true,
        .show_mailbox = false,
        .refresh_rate_ms = 100
    };

    /* Parse arguments */
    int parse_result = parse_arguments(argc, argv, &config);
    if (parse_result != 0) {
        return parse_result > 0 ? 0 : 1;
    }

    /* Register cleanup & signals */
    atexit(cleanup_on_exit);
    setup_signal_handlers();

    /* Banner */
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║             Ncurses Monitor - Spy Simulation               ║\n");
    printf("║                   A License to Kill                        ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n\n");

    /* Acquire backend API (students provide the implementation) */
    printf("Initializing API interface...\n");
    g_api = monitor_backend_create_api_from_shm();
    if (!g_api) {
        fprintf(stderr, "\nError: Unable to create the monitor API.\n");
        fprintf(stderr, "Make sure your backend is linked: the monitor expects monitor_backend_create_api_from_shm() provided by monitor_backend_loader_shm.o (which calls create_api_from_shm()).\n\n");
        return 1;
    }
    printf("API interface created\n");

    /* Optional: show a quick snapshot before launching Ncurses */
    simulation_state_t state;
    if (g_api->get_simulation_state &&
        g_api->get_simulation_state(g_api->context, &state) == 0) {
        printf("\nSimulation state:\n");
        printf("  Current turn: %u / 2016\n", state.current_turn);
        printf("  Day %u, %02u:%02u\n", (unsigned)(state.day + 1), (unsigned)state.hour, (unsigned)state.minute);
        printf("  State: %s\n", state.is_running ? "RUNNING" : "FINISHED");
        if (g_api->get_total_characters) {
            int num_chars = g_api->get_total_characters(g_api->context);
            printf("  Characters: %d\n", num_chars);
        }
        if (g_api->get_log_count) {
            int num_logs = g_api->get_log_count(g_api->context);
            printf("  Events: %d\n", num_logs);
        }
    }

    /* Create the monitor (takes ownership of g_api) */
    printf("\nStarting the Ncurses interface...\n");
    usleep(300000); /* Quick pause to let users read */

    g_monitor = spy_monitor_create(g_api);
    if (!g_monitor) {
        fprintf(stderr, "\nError: Unable to create the Ncurses monitor.\n");
        fprintf(stderr, "Check that Ncurses is installed and the terminal is interactive (min 80x24).\n");
        /* g_api is NOT destroyed here — spy_monitor_create() failed and did not take ownership */
        if (g_api && g_api->destroy) {
            g_api->destroy(g_api);
        }
        g_api = NULL;
        return 1;
    }

    /* Apply configuration */
    spy_monitor_set_config(g_monitor, &config);

    /* Run main loop (returns when user quits or simulation ends) */
    ret = spy_monitor_run(g_monitor);

    /* Ending message (before cleanup to keep stdio usable) */
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════╗\n");
    printf("║                      Monitor finished                      ║\n");
    printf("╚════════════════════════════════════════════════════════════╝\n");

    /* Note: we do not access g_api after monitor_run, since monitor owns & will
       destroy it in cleanup(). If you need final stats, query them BEFORE destroy. */

    printf("\n");
    return ret;
}
