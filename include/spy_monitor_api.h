/**
 * @file spy_monitor_api.h
 * @brief Abstraction interface for the simulation monitor (stable contract)
 *
 * This header defines the ONLY contract the Ncurses monitor knows.
 * It must NOT be modified by students.
 *
 * Design goals:
 *  - Full decoupling (Bridge/Strategy): UI calls through this table only.
 *  - Opaque backend: 'context' hides any shared-memory layout or test backend.
 *  - Portability: no POSIX types in the public surface (works on Linux/macOS).
 *  - Thread-safety: all callbacks must be reentrant and safe under concurrency.
 *  - Clear invariants and return codes: 0 on success, -1 on error.
 */

#ifndef SPY_MONITOR_API_H
#define SPY_MONITOR_API_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/* ========================================================================== */
/*                                 VERSIONING                                 */
/* ========================================================================== */

/** Public API version consumed by the monitor binary. */
#define SPY_MONITOR_API_VERSION_MAJOR 1u
#define SPY_MONITOR_API_VERSION_MINOR 0u

/** UTF-8, NUL-terminated strings everywhere unless stated otherwise. */
#define SPY_MONITOR_STRING_ENCODING "UTF-8"

/* ========================================================================== */
/*                                  CONSTANTS                                 */
/* ========================================================================== */

#define CITY_SIZE 7

/* Upper bounds used by the monitor to validate values returned by the API. */
#define MAX_CHARACTERS 134  /* 127 citizens + 3 agents + 1 case officer + 1 counter-intel + 2 reserve */
#define MAX_BUILDINGS  22   /* 1 city hall + 8 companies + 2 supermarkets + 11 residential buildings */

#define MAX_LOG_ENTRIES    1000
#define MAX_MESSAGE_LENGTH 256

/* ========================================================================== */
/*                                 ENUMERATIONS                               */
/* ========================================================================== */

/**
 * @brief Niveau de suspicion du personnage
 */
typedef enum {
    SUSPICION_NONE = 0,
    SUSPICION_WATCHED,
    SUSPICION_STRONGLY_SUSPECTED,
    SUSPICION_CONFIRMED_ENEMY
} suspicion_level_t;


/** @brief Building types. */
typedef enum {
    BUILDING_NONE = 0,
    BUILDING_CITY_HALL,
    BUILDING_COMPANY,
    BUILDING_SUPERMARKET,
    BUILDING_RESIDENTIAL
} building_type_t;

/** @brief Character types. */
typedef enum {
    CHARACTER_CITIZEN = 0,
    CHARACTER_SPY_AGENT,
    CHARACTER_SPY_AGENT_LICENSE_TO_KILL,
    CHARACTER_CASE_OFFICER,
    CHARACTER_COUNTER_OFFICER
} character_type_t;

/** @brief Health status of a character. */
typedef enum {
    HEALTH_DEAD      = 0,
    HEALTH_CRITICAL  = 1,
    HEALTH_WOUNDED   = 2,
    HEALTH_INJURED   = 3,
    HEALTH_HURT      = 4,
    HEALTH_HEALTHY   = 10
} health_status_t;

/** @brief Current activity of a character. */
typedef enum {
    ACTIVITY_IDLE = 0,
    ACTIVITY_MOVING,
    ACTIVITY_WORKING,
    ACTIVITY_SHOPPING,
    ACTIVITY_RESTING,
    ACTIVITY_SCOUTING,
    ACTIVITY_STEALING,
    ACTIVITY_MAILBOX_DROP,
    ACTIVITY_MAILBOX_COLLECT,
    ACTIVITY_FLEEING,
    ACTIVITY_FIGHTING,
    ACTIVITY_SURVEILLANCE
} activity_t;

/** @brief Importance of a stolen piece of information. */
typedef enum {
    INFO_VERY_LOW = 2,
    INFO_LOW      = 3,
    INFO_MEDIUM   = 6,
    INFO_STRONG   = 9,
    INFO_CRUCIAL  = 10
} information_importance_t;

/** @brief Event type. */
typedef enum {
    EVENT_INFO = 0,
    EVENT_WARNING,
    EVENT_ALERT,
    EVENT_COMBAT,
    EVENT_THEFT,
    EVENT_DETECTION,
    EVENT_NETWORK_DISSOLVED
} event_type_t;

/* ========================================================================== */
/*                                   STRUCTS                                  */
/* ========================================================================== */

/** @brief Position on the city grid. */
typedef struct {
    int8_t x;  /* 0..CITY_SIZE-1 */
    int8_t y;  /* 0..CITY_SIZE-1 */
} position_t;

/** @brief Building information exposed to the UI. */
typedef struct {
    building_type_t type;
    position_t      pos;
    uint8_t         capacity;           /* Maximum capacity (0 allowed for NONE). */
    uint8_t         current_occupancy;  /* Must be <= capacity when capacity > 0. */
    uint8_t         num_employees;      /* For companies, otherwise 0. */
    bool            has_mailbox;        /* True if a dead drop mailbox is present. */
    char            name[32];           /* UTF-8, NUL-terminated. */
} building_info_t;

/** @brief Character information exposed to the UI. */
typedef struct {
    uint32_t         id;
    character_type_t type;
    position_t       position;
    position_t      /* ===== LOG ADDITION (optional for the monitor) ===== */
     home;            /* Home position. */
    position_t       workplace;       /* Workplace position (citizens). */
    health_status_t  health;
    uint8_t          health_points;   /* 0..10 (inclusive). */
    activity_t       activity;
    bool             is_suspected;    /* Marked by counter-intelligence. */
    uint16_t         rest_turns_needed;
    char             name[32];        /* UTF-8, NUL-terminated. */
    suspicion_level_t suspicion;      /**< Niveau de suspicion */
    uint8_t turns_immobile;          /**< Nombre de tours immobile */
    uint8_t suspicion_alerts;        /**< Compteur d’alertes */
} character_info_t;

/** @brief Aggregated statistics. */
typedef struct {
    uint32_t successful_thefts;
    uint32_t failed_thefts;
    uint32_t messages_sent;
    uint32_t messages_intercepted;
    uint32_t combats;
    uint32_t casualties;
    uint32_t detections;
    uint32_t crucial_info_stolen;
    uint32_t strong_info_stolen;
    uint32_t medium_info_stolen;
    uint32_t low_info_stolen;
    uint32_t very_low_info_stolen;
} simulation_stats_t;

/** @brief Log entry (chronological order). */
typedef struct {
    uint32_t turn;                              /* 0..2016 (inclusive). */
    event_type_t type;
    char      message[MAX_MESSAGE_LENGTH];      /* UTF-8, NUL-terminated. */
    uint64_t  timestamp;                        /* Seconds since epoch (or similar). */
} log_entry_t;

/** @brief Global simulation state. */
typedef struct {
    uint32_t current_turn;   /* 0..2016 (inclusive). */
    uint8_t  day;            /* 0..13 (14 days). */
    uint8_t  hour;           /* 0..23. */
    uint8_t  minute;         /* 0..59 (multiples of 10 in the reference simulation). */
    bool     is_running;     /* True while simulation is active. */
    bool     network_dissolved;
    simulation_stats_t stats;
} simulation_state_t;

/* ========================================================================== */
/*                             ABSTRACTION INTERFACE                          */
/* ========================================================================== */

/**
 * @brief Main API table.
 *
 * Concurrency & Ownership:
 *  - All functions must be thread-safe and reentrant.
 *  - Output pointers (state/building/character/entry) are owned by the caller;
 *    the implementation must COPY data into them and must NOT retain their addresses.
 *  - Functions must return quickly; no unbounded busy-waits.
 *  - Return 0 on success, -1 on error (invalid args, out-of-range, unavailable data).
 */
typedef struct spy_monitor_api {
    /* Opaque backend context (e.g., shared memory handle, test context). */
    void *context;

    /* Optional: implementation versioning for diagnostics (can be NULL). */
    const char *impl_name;       /* e.g., "shm-posix-backend". */
    uint32_t    impl_version_major;
    uint32_t    impl_version_minor;

    /* ===== GLOBAL STATE ACCESS ===== */
    int (*get_simulation_state)(void *context, simulation_state_t *state);

    /* ===== BUILDING ACCESS ===== */
    int (*get_building_at)(void *context, position_t pos, building_info_t *building);
    int (*get_characters_count_at)(void *context, position_t pos);

    /* ===== CHARACTER ACCESS ===== */
    int (*get_total_characters)(void *context);
    int (*get_character_by_index)(void *context, int index, character_info_t *character);
    int (*get_character_by_id)(void *context, uint32_t id, character_info_t *character);

    /* ===== LOG ACCESS ===== */
    int (*get_log_count)(void *context);
    int (*get_log_entry)(void *context, int index, log_entry_t *entry);

    /* ===== LOG ADDITION (optional for the monitor) ===== */
    int (*add_log_entry)(void *context, event_type_t type, const char *message);

    /* ===== LIFECYCLE =====
     * The monitor wi

typedef struct {
ll call destroy(api) when it no longer needs the backend.
     * The implementation must free any heap allocations and detach resources.
     */
    void (*destroy)(struct spy_monitor_api *api);

} spy_monitor_api_t;

/* ========================================================================== */
/*                                  UTILITIES                                 */
/* ========================================================================== */

/* String conversions return static or thread-local buffers (read-only). */
const char *building_type_to_string(building_type_t type);
const char *character_type_to_string(character_type_t type);
const char *activity_to_string(activity_t activity);
const char *event_type_to_string(event_type_t type);

/** @brief Convert a turn index to (day, hour, minute). */
void turn_to_time(uint32_t turn, uint8_t *day, uint8_t *hour, uint8_t *minute);

/* ========================================================================== */
/*                       STUDENT-PROVIDED FACTORY (REQUIRED)                  */
/* ========================================================================== */

/**
 * @brief Factory implemented by students to provide a ready-to-use backend.
 *
 * The implementation typically:
 *  - attaches/initializes its resources (e.g., POSIX shared memory, semaphores),
 *  - allocates and fills a spy_monitor_api_t,
 *  - sets all required function pointers and 'destroy',
 *  - returns a non-NULL pointer on success (NULL on failure).
 *
 * The monitor calls only this entry point; it never touches your SHM directly.
 */
spy_monitor_api_t *create_your_api_implementation(void);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* SPY_MONITOR_API_H */
