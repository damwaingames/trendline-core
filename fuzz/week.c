#include <limits.h>

#include "bytes.h"
#include "trendline_core.h"

static const int UNTOUCHED = -12345;

/* Usually one near the middle, or else extreme or anything at all. */
static int whole(struct bytes *bytes, int middle, int spread) {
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

static int day(struct bytes *bytes) { return whole(bytes, 20458, 60); }

static int phase(struct bytes *bytes) {
    uint8_t kind;
    take(bytes, &kind, sizeof kind);
    return kind < 250 ? kind % 4 : kind - 252;
}

/* Usually one that can be used, as one bad one is enough to refuse them all. */
static void extras(struct bytes *bytes, double extra[7]) {
    uint8_t kind;
    take(bytes, &kind, sizeof kind);
    for (int i = 0; i < 7; i++) {
        extra[i] = kind < 100 ? 0 : fabs(number(bytes, 300));
        extra[i] = kind < 240 && !(extra[i] <= 1e6) ? 0 : extra[i];
    }
}

/* Lists are exactly the right size, so that going past the end is caught. */
static double *doubles(struct bytes *bytes, size_t count, double usual) {
    double *list = malloc(count * sizeof *list);
    for (size_t i = 0; i < count; i++) {
        list[i] = number(bytes, usual);
    }
    return list;
}

static int *wholes(struct bytes *bytes, size_t count, int (*next)(struct bytes *)) {
    int *list = malloc(count * sizeof *list);
    for (size_t i = 0; i < count; i++) {
        list[i] = next(bytes);
    }
    return list;
}

static int by_date(const void *one, const void *other) {
    int first = *(const int *)one, second = *(const int *)other;
    return (first > second) - (first < second);
}

/* In order, as otherwise they'd nearly always be refused. */
static int *dates(struct bytes *bytes, size_t count) {
    int *list = wholes(bytes, count, day);
    qsort(list, count, sizeof *list, by_date);
    return list;
}

static int target(struct bytes *bytes) { return whole(bytes, 2200, 800); }

static size_t some(struct bytes *bytes, size_t most) {
    uint8_t count;
    take(bytes, &count, sizeof count);
    return count % (most + 1);
}

/* Rounding each day can move the week's total by half a calorie a day. */
static void check_average(const int days[7], int kcal) {
    double total = 0;
    for (int i = 0; i < 7; i++) {
        total += days[i];
    }
    check(fabs(total - 7.0 * kcal) <= 3.51);
}

static void split(struct bytes *bytes) {
    double extra[7];
    extras(bytes, extra);
    int kcal = target(bytes), days[7] = {UNTOUCHED};
    if (tl_split(kcal, extra, days) == TL_OK) {
        check_average(days, kcal);
    } else {
        check(days[0] == UNTOUCHED);
    }
}

static void plan_week(struct bytes *bytes) {
    size_t days = some(bytes, 40), given = some(bytes, 4), replaced = 0;
    double extra[7];
    extras(bytes, extra);
    double *trend_kg = doubles(bytes, days, 80), *kcal = doubles(bytes, days, 2300);
    double *food_water_kg = doubles(bytes, days, 1);
    /* Neither can be missing. */
    for (size_t i = 0; i < days; i++) {
        trend_kg[i] = isnan(trend_kg[i]) ? 80 : trend_kg[i];
        food_water_kg[i] = isnan(food_water_kg[i]) ? 0 : food_water_kg[i];
    }
    int *given_start = dates(bytes, given);
    int *given_kcal = wholes(bytes, given, target);
    int *given_phase = wholes(bytes, given, phase);
    int first_day = day(bytes), today = day(bytes), start = day(bytes);
    double tdee = number(bytes, 2500), rate = number(bytes, 0.5);
    double calorie_floor = number(bytes, 1500);
    for (size_t i = 0; i < given; i++) {
        replaced = given_start[i] == start ? 7 : replaced;
    }
    int *replaces = wholes(bytes, replaced, target);
    struct tl_plan plan = {.limit = UNTOUCHED};
    if (tl_plan_week(first_day, trend_kg, food_water_kg, kcal, days, tdee, today, start,
                     phase(bytes), rate, calorie_floor, extra, given_start, given_kcal,
                     given_phase, given, replaces, replaced, &plan) == TL_OK) {
        check(TL_LIMIT_NONE <= plan.limit && plan.limit <= TL_LIMIT_FLOOR);
        for (int i = 0; i < 7; i++) {
            bool kept = replaced && start + i < today;
            check(!kept || plan.days[i] == replaces[i]);
            check(kept || isnan(calorie_floor) || plan.days[i] >= calorie_floor - 1.01);
        }
        if (!replaced) {
            check_average(plan.days, plan.target);
        }
    } else {
        check(plan.limit == UNTOUCHED);
    }
    free(replaces);
    free(given_phase);
    free(given_kcal);
    free(given_start);
    free(food_water_kg);
    free(kcal);
    free(trend_kg);
}

static void week_due(struct bytes *bytes) {
    double extra[7];
    extras(bytes, extra);
    struct tl_saved_week saved = {
        .rate = number(bytes, 0.5),
        .floor = number(bytes, 1500),
        .start = day(bytes),
        .since = day(bytes),
        .kcal = target(bytes),
        .phase = phase(bytes),
    };
    if (tl_split(saved.kcal, extra, saved.days) == TL_REFUSED) {
        saved.days[0] = target(bytes);
    }
    bool has_saved = some(bytes, 3);
    int today = day(bytes), due = UNTOUCHED, start = UNTOUCHED;
    if (tl_week_due(today, (int)some(bytes, 3), phase(bytes), number(bytes, 0.5),
                    number(bytes, 1500), extra, has_saved ? &saved : NULL, &due,
                    &start) == TL_OK) {
        check(due == 0 || due == 1);
        check(due ? start == today || (has_saved && start == saved.start)
                  : start == UNTOUCHED);
    } else {
        check(due == UNTOUCHED && start == UNTOUCHED);
    }
}

static void weeks_cutting(struct bytes *bytes) {
    size_t breaks = some(bytes, 3), given = some(bytes, 8);
    int *ends = dates(bytes, 2 * breaks);
    int *break_first = malloc(breaks * sizeof *break_first);
    int *break_last = malloc(breaks * sizeof *break_last);
    for (size_t i = 0; i < breaks; i++) {
        break_first[i] = ends[2 * i];
        break_last[i] = ends[2 * i + 1];
    }
    free(ends);
    int *given_start = dates(bytes, given);
    int *given_phase = wholes(bytes, given, phase);
    int first_weigh_in = day(bytes), today = day(bytes), weeks = UNTOUCHED;
    if (tl_weeks_cutting(first_weigh_in, break_first, break_last, breaks, given_start,
                         given_phase, given, today, &weeks) == TL_OK) {
        check(weeks >= 0 || first_weigh_in > today);
    } else {
        check(weeks == UNTOUCHED);
    }
    free(given_phase);
    free(given_start);
    free(break_last);
    free(break_first);
}

static void eats_more_unlogged(struct bytes *bytes) {
    size_t days = some(bytes, 60), given = some(bytes, 4);
    double *unlogged_kcal = doubles(bytes, days, 400);
    double *kcal = doubles(bytes, days, 2300);
    int *given_start = dates(bytes, given);
    int *given_since = wholes(bytes, given, day);
    int start = day(bytes), since = day(bytes), mention = UNTOUCHED;
    int answer =
        tl_eats_more_unlogged(day(bytes), unlogged_kcal, kcal, days, given_start,
                              given_since, given, start, since, &mention);
    check(answer == TL_OK ? mention == 0 || mention == 1 : mention == UNTOUCHED);
    free(given_since);
    free(given_start);
    free(kcal);
    free(unlogged_kcal);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static void (*const each[])(struct bytes *) = {
        split, plan_week, week_due, weeks_cutting, eats_more_unlogged,
    };
    struct bytes bytes = {data, size};
    each[some(&bytes, 4)](&bytes);
    return 0;
}
