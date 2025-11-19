/**
 * @file spy_monitor_api.c
 * @brief Implementation of API utility functions (do not depend on backend)
 */

#include "spy_monitor_api.h"

/* ========================================================================== */
/*                              CONVERSION FUNCTIONS                           */
/* ========================================================================== */

const char *building_type_to_string(building_type_t type) {
    switch (type) {
        case BUILDING_NONE:         return "None";
        case BUILDING_CITY_HALL:    return "City Hall";
        case BUILDING_COMPANY:      return "Company";
        case BUILDING_SUPERMARKET:  return "Supermarket";
        case BUILDING_RESIDENTIAL:  return "Residential";
        default:                    return "Unknown";
    }
}

const char *character_type_to_string(character_type_t type) {
    switch (type) {
        case CHARACTER_CITIZEN:                   return "Citizen";
        case CHARACTER_SPY_AGENT:                 return "Spy agent";
        case CHARACTER_SPY_AGENT_LICENSE_TO_KILL: return "Spy agent (license to kill)";
        case CHARACTER_CASE_OFFICER:              return "Case officer";
        case CHARACTER_COUNTER_OFFICER:           return "Counterintelligence officer";
        default:                                  return "Unknown";
    }
}

const char *activity_to_string(activity_t activity) {
    switch (activity) {
        case ACTIVITY_IDLE:            return "Idle";
        case ACTIVITY_MOVING:          return "Moving";
        case ACTIVITY_WORKING:         return "Working";
        case ACTIVITY_SHOPPING:        return "Shopping";
        case ACTIVITY_RESTING:         return "Resting";
        case ACTIVITY_SCOUTING:        return "Scouting";
        case ACTIVITY_STEALING:        return "Stealing information";
        case ACTIVITY_MAILBOX_DROP:    return "Mailbox drop";
        case ACTIVITY_MAILBOX_COLLECT: return "Mailbox collect";
        case ACTIVITY_FLEEING:         return "Fleeing";
        case ACTIVITY_FIGHTING:        return "Fighting";
        case ACTIVITY_SURVEILLANCE:    return "Surveillance";
        default:                       return "Unknown";
    }
}

const char *event_type_to_string(event_type_t type) {
    switch (type) {
        case EVENT_INFO:               return "INFO";
        case EVENT_WARNING:            return "WARNING";
        case EVENT_ALERT:              return "ALERT";
        case EVENT_COMBAT:             return "COMBAT";
        case EVENT_THEFT:              return "THEFT";
        case EVENT_DETECTION:          return "DETECTION";
        case EVENT_NETWORK_DISSOLVED:  return "NETWORK DISSOLVED";
        default:                       return "EVENT";
    }
}

/* ========================================================================== */
/*                                 CALCULATION                                */
/* ========================================================================== */

void turn_to_time(uint32_t turn, uint8_t *day, uint8_t *hour, uint8_t *minute) {
    if (!day || !hour || !minute) {
        return;
    }

    /* One turn = 10 in-simulation minutes */
    const uint32_t total_minutes = turn * 10U;

    *day = (uint8_t)(total_minutes / (24U * 60U));
    const uint32_t remaining = total_minutes % (24U * 60U);
    *hour = (uint8_t)(remaining / 60U);
    *minute = (uint8_t)(remaining % 60U);
}
