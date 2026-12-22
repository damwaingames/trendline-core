#ifndef SHARED_H
#define SHARED_H

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

static const double KCAL_PER_KG = 7700;

static inline bool within(double low, double value, double high) {
    return low <= value && value <= high;
}

/* Calories for each day, or NaN. */
static inline bool usable_kcal(const double *kcal, size_t days) {
    for (size_t day = 0; day < days; day++) {
        if (!isnan(kcal[day]) && !within(0, kcal[day], 1e6)) {
            return false;
        }
    }
    return true;
}

/* Adds up as carefully as Python's sum does, by keeping what each step rounds off. */
struct sum {
    double total;
    double lost;
};

static inline void add(struct sum *sum, double value) {
    double total = sum->total + value;
    if (fabs(sum->total) >= fabs(value)) {
        sum->lost += (sum->total - total) + value;
    } else {
        sum->lost += (value - total) + sum->total;
    }
    sum->total = total;
}

static inline double added_up(struct sum sum) { return sum.total + sum.lost; }

#endif
