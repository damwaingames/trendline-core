#ifndef BYTES_H
#define BYTES_H

#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct bytes {
    const uint8_t *next;
    size_t left;
};

static inline void take(struct bytes *bytes, void *into, size_t size) {
    memset(into, 0, size);
    size_t some = size < bytes->left ? size : bytes->left;
    memcpy(into, bytes->next, some);
    bytes->next += some;
    bytes->left -= some;
}

/* Usually one from 0 to twice the usual, or else missing, extreme or anything at all.
   Random bytes on their own would nearly always be refused. */
static inline double number(struct bytes *bytes, double usual) {
    static const double extremes[] = {0,   -1,   0.1,  1,       2000,    699.9,
                                      1e6, -1e6, 1e-9, DBL_MIN, DBL_MAX, INFINITY};
    uint8_t kind;
    take(bytes, &kind, sizeof kind);
    if (kind < 40) {
        return NAN;
    }
    if (kind < 60) {
        return extremes[kind % (sizeof extremes / sizeof *extremes)];
    }
    if (kind < 64) {
        double any;
        take(bytes, &any, sizeof any);
        return any;
    }
    uint16_t share;
    take(bytes, &share, sizeof share);
    return usual * share / 32768;
}

static inline void check(bool right) {
    if (!right) {
        abort();
    }
}

#endif
