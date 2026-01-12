#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdatomic.h>
#include <stdbool.h>

#include "backend_shm.h"

#define MAX_SUSPICION 3
static int suspicion[NB_CHARACTERS];

static bool is_night(uint8_t hour) {
    return (hour >= 20 || hour < 6);
}

static int manhattan(position_t a, position_t b) {
    return abs(a.x - b.x) + abs(a.y - b.y);
}



int main(int argc, char *argv[]) {
    if (!shm_attach()) {
        fprintf(stderr, "SHM not ready yet (stub)\n");
    }
    puts("Process stub running.");
    return EXIT_SUCCESS;
}
