#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdatomic.h>
#include <stdbool.h>

#include "backend_shm.h"


int main(int argc, char *argv[]) {
    if (!shm_attach()) {
        fprintf(stderr, "SHM not ready yet (stub)\n");
    }
    puts("Process stub running.");
    return EXIT_SUCCESS;
}
