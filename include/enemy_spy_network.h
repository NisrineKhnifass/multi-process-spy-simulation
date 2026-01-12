#ifndef ENEMY_SPY_NETWORK_H
#define ENEMY_SPY_NETWORK_H

#include "backend_shm.h"

bool is_night(uint8_t hour);
internal_building_t* get_nearby_company(shm_model_t *shm, position_t pos);

#endif
