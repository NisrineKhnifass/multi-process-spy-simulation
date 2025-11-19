/**
 * @file spy_monitor.h
 * @brief Ncurses monitor for the spy simulation (UI-only, SHM-agnostic)
 *
 * The monitor is fully decoupled from any shared-memory implementation.
 * It talks EXCLUSIVELY through spy_monitor_api_t (see spy_monitor_api.h).
 *
 * Ownership & lifecycle:
 *  - spy_monitor_create() TAKES OWNERSHIP of the spy_monitor_api_t pointer.
 *  - spy_monitor_destroy() will call api->destroy(api) if non-NULL.
 *  - The monitor never accesses SHM or POSIX primitives directly.
 *
 * Portability:
 *  - Works on Linux and macOS with system-provided ncurses.
 *  - No POSIX types are exposed in this header.
 */

#ifndef SPY_MONITOR_H
#define SPY_MONITOR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "spy_monitor_api.h"
#include <ncurses.h>
#include <stdbool.h>
#include <stdint.h>

/* ========================================================================== */
/*                                  CONSTANTS                                 */
/* ========================================================================== */

#define COLOR_CITIZEN          1
#define COLOR_SPY_AGENT        2
#define COLOR_SPY_LICENSE      3
#define COLOR_CASE_OFFICER     4
#define COLOR_COUNTER_OFFICER  5
#define COLOR_BUILDING_HALL    6
#define COLOR_BUILDING_COMPANY 7
#define COLOR_BUILDING_MARKET  8
#define COLOR_BUILDING_HOME    9
#define COLOR_WARNING          10
#define COLOR_ALERT            11
#define COLOR_INFO             12

/* ========================================================================== */
/*                                   TYPES                                    */
/* ========================================================================== */

/**
 * @brief Monitor display configuration
 *
 * The monitor reads these flags every refresh; callers may update the
 * configuration at runtime via spy_monitor_set_config().
 */
typedef struct {
    bool     show_grid;            /* Show grid */
    bool     show_character_ids;   /* Show character IDs */
    bool     show_health_bars;     /* Show health bars */
    bool     auto_scroll_logs;     /* Auto-scroll logs */
    bool     highlight_suspects;   /* Highlight suspects */
    bool     show_mailbox;         /* Reveal mailbox position */
    uint32_t refresh_rate_ms;      /* Refresh rate (ms) */
} monitor_config_t;

/**
 * @brief Internal monitor state (opaque to users of the API)
 *
 * Exposed for testing and white-box checks; regular users should treat
 * this as opaque and rely on the public functions only.
 */
typedef struct {
    spy_monitor_api_t *api;        /* Data access interface (owned by monitor) */
    monitor_config_t   config;     /* Display configuration */

    /* Ncurses windows */
    WINDOW *win_main;              /* Main window */
    WINDOW *win_map;               /* City map */
    WINDOW *win_status;            /* Status bar (time, turn) */
    WINDOW *win_info;              /* Detailed information */
    WINDOW *win_stats;             /* Statistics */
    WINDOW *win_logs;              /* Event log */
    WINDOW *win_help;              /* Help/controls */

    /* Display state */
    int   selected_character;      /* Selected character (-1 if none) */
    int   log_scroll_offset;       /* Log scroll offset */
    bool  is_running;              /* Monitor active */
    bool  paused;                  /* Display paused */
} spy_monitor_t;

/* ========================================================================== */
/*                               PUBLIC FUNCTIONS                             */
/* ========================================================================== */

/**
 * @brief Creates and initializes the monitor
 *
 * Ownership: this function TAKES OWNERSHIP of @p api and will call
 * api->destroy(api) during spy_monitor_destroy().
 *
 * @param api Simulation data access interface (must be non-NULL and valid)
 * @return Pointer to the monitor, or NULL on error (api is NOT destroyed on failure)
 */
spy_monitor_t *spy_monitor_create(spy_monitor_api_t *api);

/**
 * @brief Destroys the monitor and frees resources
 *
 * Calls endwin() and delwin() as needed.
 * If monitor->api is non-NULL and provides destroy(), it will be called.
 *
 * @param monitor Monitor to destroy (NULL-safe)
 */
void spy_monitor_destroy(spy_monitor_t *monitor);

/**
 * @brief Runs the monitor main loop
 *
 * Blocks until the user quits or the simulation ends.
 *
 * @param monitor Monitor to run
 * @return 0 on success, -1 on error
 */
int spy_monitor_run(spy_monitor_t *monitor);

/**
 * @brief Refreshes the monitor display
 *
 * Call periodically to update the screen.
 *
 * @param monitor Monitor to refresh
 * @return 0 on success, -1 on error
 */
int spy_monitor_refresh(spy_monitor_t *monitor);

/**
 * @brief Configures display options
 *
 * Thread-safety: to be called from the UI thread.
 *
 * @param monitor Monitor to configure
 * @param config  New configuration (must be non-NULL)
 */
void spy_monitor_set_config(spy_monitor_t *monitor, const monitor_config_t *config);

/**
 * @brief Gets the current configuration
 *
 * @param monitor Monitor (must be non-NULL)
 * @param config  Output structure to fill (must be non-NULL)
 */
void spy_monitor_get_config(spy_monitor_t *monitor, monitor_config_t *config);

/* ========================================================================== */
/*                 INTERNAL FUNCTIONS (EXPOSED FOR TESTING)                   */
/* ========================================================================== */

/**
 * @brief Initializes Ncurses colors
 */
void spy_monitor_init_colors(void);

/**
 * @brief Draws the city map
 */
void spy_monitor_draw_map(spy_monitor_t *monitor);

/**
 * @brief Draws the status bar
 */
void spy_monitor_draw_status(spy_monitor_t *monitor);

/**
 * @brief Draws detailed information
 */
void spy_monitor_draw_info(spy_monitor_t *monitor);

/**
 * @brief Draws statistics
 */
void spy_monitor_draw_stats(spy_monitor_t *monitor);

/**
 * @brief Draws the event log
 */
void spy_monitor_draw_logs(spy_monitor_t *monitor);

/**
 * @brief Draws help/controls
 */
void spy_monitor_draw_help(spy_monitor_t *monitor);

/**
 * @brief Handles keyboard events
 *
 * @param monitor Monitor
 * @param ch      Input character
 * @return true to continue, false to quit
 */
bool spy_monitor_handle_input(spy_monitor_t *monitor, int ch);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* SPY_MONITOR_H */
