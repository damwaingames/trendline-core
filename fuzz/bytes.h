#ifndef BYTES_H
#define BYTES_H

#include <float.h>
#include <limits.h>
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

/* Usually one near the middle, or else extreme or anything at all. */
static inline int whole(struct bytes *bytes, int middle, int spread) {
    static const int extremes[] = {0,          -1,      1,          INT_MAX,
                                   INT_MIN,    3000000, -3000000,   3000001,
                                   1000000000, 7,       -1000000000};
    uint8_t kind;
    take(bytes, &kind, sizeof kind);
    if (kind < 16) {
        return extremes[kind % (sizeof extremes / sizeof *extremes)];
    }
    if (kind < 18) {
        int any;
        take(bytes, &any, sizeof any);
        return any;
    }
    uint16_t share;
    take(bytes, &share, sizeof share);
    return middle - spread + share % (2 * spread + 1);
}

static inline int day(struct bytes *bytes) { return whole(bytes, 20458, 60); }

/* Lists are exactly the right size, so that going past the end is caught. */
static inline double *doubles(struct bytes *bytes, size_t count, double usual) {
    double *list = malloc(count * sizeof *list);
    for (size_t i = 0; i < count; i++) {
        list[i] = number(bytes, usual);
    }
    return list;
}

static inline int *wholes(struct bytes *bytes, size_t count,
                          int (*next)(struct bytes *)) {
    int *list = malloc(count * sizeof *list);
    for (size_t i = 0; i < count; i++) {
        list[i] = next(bytes);
    }
    return list;
}

static inline size_t some(struct bytes *bytes, size_t most) {
    uint8_t count;
    take(bytes, &count, sizeof count);
    return count % (most + 1);
}

static const int UNTOUCHED = -12345;

static inline void check(bool right) {
    if (!right) {
        abort();
    }
}

#endif
