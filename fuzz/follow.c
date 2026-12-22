#include <float.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "trendline_core.h"

struct bytes {
    const uint8_t *next;
    size_t left;
};

static void take(struct bytes *bytes, void *into, size_t size) {
    memset(into, 0, size);
    size_t some = size < bytes->left ? size : bytes->left;
    memcpy(into, bytes->next, some);
    bytes->next += some;
    bytes->left -= some;
}

/* Usually one from 0 to twice the usual, or else missing, extreme or anything at all.
   Random bytes on their own would nearly always be refused. */
static double number(struct bytes *bytes, double usual) {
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

/* Usually the usual one, as one bad setting is enough to refuse them all. */
static double setting(struct bytes *bytes, double usual) {
    uint8_t kind;
    take(bytes, &kind, sizeof kind);
    return kind < 200 ? usual : number(bytes, usual);
}

static void check(bool right) {
    if (!right) {
        abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    struct bytes bytes = {data, size};
    const struct tl_settings usual = tl_usual_settings;
    struct tl_settings settings = {
        .water_fade = setting(&bytes, usual.water_fade),
        .water_sd = setting(&bytes, usual.water_sd),
        .unguessed_water_sd = setting(&bytes, usual.unguessed_water_sd),
        .noise_sd = setting(&bytes, usual.noise_sd),
        .drift_sd = setting(&bytes, usual.drift_sd),
        .first_climb_sd = setting(&bytes, usual.first_climb_sd),
        .climb_fade = setting(&bytes, usual.climb_fade),
        .climb_sd = setting(&bytes, usual.climb_sd),
        .food_water = setting(&bytes, usual.food_water),
        .food_water_sd = setting(&bytes, usual.food_water_sd),
        .unlogged_sd = setting(&bytes, usual.unlogged_sd),
    };
    double guess = number(&bytes, 2500);

    /* Exactly the right size, so that going past the end is caught. */
    size_t days = bytes.left / 6;
    double *weight_kg = malloc(days * sizeof *weight_kg);
    double *kcal = malloc(days * sizeof *kcal);
    struct tl_day *found = malloc(days * sizeof *found);
    for (size_t day = 0; day < days; day++) {
        weight_kg[day] = number(&bytes, 80);
        kcal[day] = number(&bytes, 2500);
        found[day].set_aside = -1;
    }

    size_t offset = SIZE_MAX, count = 0;
    int answer =
        tl_follow(weight_kg, kcal, days, guess, &settings, &offset, &count, found);
    if (answer == TL_OK) {
        check(count > 0 && offset < days && count <= days - offset);
        check(!isnan(weight_kg[offset]) && !isnan(weight_kg[offset + count - 1]));
        for (size_t i = 0; i < count; i++) {
            const struct tl_day *day = &found[i];
            check(isfinite(day->trend_kg) && isfinite(day->tdee));
            check(isfinite(day->tdee_sd) && isfinite(day->food_water_kg));
            check(isfinite(day->unlogged_kcal));
            if (isnan(weight_kg[offset + i])) {
                check(isnan(day->miss_kg) && isnan(day->miss_variance));
                check(day->set_aside == 0);
            } else {
                check(isfinite(day->miss_kg) && isfinite(day->miss_variance));
                check(day->miss_variance > 0);
                check(day->set_aside == 0 || day->set_aside == 1);
            }
        }
    } else {
        check(answer == TL_REFUSED && offset == SIZE_MAX && count == 0);
    }
    for (size_t day = count; day < days; day++) {
        check(found[day].set_aside == -1);
    }
    free(found);
    free(kcal);
    free(weight_kg);
    return 0;
}
