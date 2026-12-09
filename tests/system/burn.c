/*
 * Herramienta de las pruebas de sistema: consume un núcleo completo durante N
 * segundos y, opcionalmente, se cambia el nombre para identificarla en el log.
 *   ms-burn SEGUNDOS [NOMBRE]
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <time.h>

static double elapsed_since(const struct timespec *start) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)(now.tv_sec - start->tv_sec) + (double)(now.tv_nsec - start->tv_nsec) / 1e9;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "uso: ms-burn SEGUNDOS [NOMBRE]\n");
        return 2;
    }
    double seconds = atof(argv[1]);
    if (argc > 2) {
        prctl(PR_SET_NAME, argv[2], 0, 0, 0);
    }
    struct timespec start;
    clock_gettime(CLOCK_MONOTONIC, &start);
    volatile unsigned long spin = 0;
    while (elapsed_since(&start) < seconds) {
        for (int i = 0; i < 1000000; i++) {
            spin++;
        }
    }
    return 0;
}
