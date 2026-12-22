#include "trendline_core.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

/* What the filter tracks: true weight, temporary water, TDEE, how fast TDEE is
   climbing, how much water comes with 1,000 kcal a day, and how much more they eat on
   days they don't log. */
enum { WEIGHT, WATER, TDEE, CLIMB, PER_1000, UNLOGGED, PARTS };

static const double KCAL_PER_KG = 7700;

/* How far off a day's calories might be: guessed from recent days, or unknown. */
static const double MISSED_DAY_SD = 600;
static const double UNKNOWN_DAY_SD = 3000;

/* How much of each new day's water goes into the trend weight. Without any, the trend
   sat above the weigh-ins all through a long loss that was faster than the model
   expected, because the lasting gap was taken for water. Smoothing it keeps one day's
   swing from moving the trend much. */
static const double WATER_SHARE = 0.25;

/* How many days water takes to follow a change in what's eaten. */
static const double FOOD_WATER_DAYS = 5;

/* A weigh-in this many standard deviations from what the model expected is set aside,
   as a typo would be. Made-up people with no typos come no further out than 6. */
static const double SET_ASIDE_SD = 7;

const struct tl_settings tl_usual_settings = {
    .water_fade = 0.93,
    .water_sd = 1,
    .unguessed_water_sd = 1.5,
    .noise_sd = 0.5,
    .drift_sd = 10,
    .first_climb_sd = 1.5,
    .climb_fade = 0.995,
    .climb_sd = 0.35,
    .food_water = 1.5,
    .food_water_sd = 1.5,
    .unlogged_sd = 800,
};

static bool within(double low, double value, double high) {
    return low <= value && value <= high;
}

/* With settings or calories far above these limits, rounding can make a variance
   negative, and then TDEE's range is NaN. */
static bool usable(const double *weight_kg, const double *kcal, size_t days,
                   double guess, const struct tl_settings *settings) {
    const double sizes[] = {
        settings->water_sd,      settings->unguessed_water_sd, settings->drift_sd,
        settings->climb_sd,      settings->first_climb_sd,     settings->food_water,
        settings->food_water_sd, settings->unlogged_sd,
    };
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        if (!within(0, sizes[i], 2000)) {
            return false;
        }
    }
    if (!within(0, settings->water_fade, 1) || !within(0, settings->climb_fade, 1) ||
        !within(0.1, settings->noise_sd, 2000) ||
        (!isnan(guess) && !within(-1e6, guess, 1e6))) {
        return false;
    }
    bool weighed = false;
    for (size_t day = 0; day < days; day++) {
        if (!isnan(weight_kg[day])) {
            if (!(0 < weight_kg[day] && weight_kg[day] < 700)) {
                return false;
            }
            weighed = true;
        }
        if (!isnan(kcal[day]) && !within(0, kcal[day], 1e6)) {
            return false;
        }
    }
    return weighed;
}

struct filter {
    double state[PARTS];
    double spread[PARTS][PARTS];
};

struct miss {
    double kg;
    double variance;
    /* How the miss goes with each part. */
    double seen[PARTS];
};

static double square(double value) { return value * value; }

/* Adds up as carefully as Python's sum does, by keeping what each step rounds off. */
struct sum {
    double total;
    double lost;
};

static void add(struct sum *sum, double value) {
    double total = sum->total + value;
    if (fabs(sum->total) >= fabs(value)) {
        sum->lost += (sum->total - total) + value;
    } else {
        sum->lost += (value - total) + sum->total;
    }
    sum->total = total;
}

static double added_up(struct sum sum) { return sum.total + sum.lost; }

static double dot(const double ones[PARTS], const double others[PARTS]) {
    struct sum sum = {0};
    for (int i = 0; i < PARTS; i++) {
        add(&sum, ones[i] * others[i]);
    }
    return added_up(sum);
}

/* The average of their first 7 logged days, or 0 if there aren't any. */
static double first_week(const double *kcal, size_t days) {
    struct sum sum = {0};
    int logged = 0;
    for (size_t day = 0; day < days && logged < 7; day++) {
        if (!isnan(kcal[day])) {
            add(&sum, kcal[day]);
            logged++;
        }
    }
    return logged ? added_up(sum) / logged : 0;
}

/* A day's calories. */
struct eaten {
    bool known;
    double kcal;
    /* How far off they might be. */
    double sd;
    /* How much to add of what they tend to eat on unlogged days, from 0 to 1. */
    double unlogged;
};

/* What was logged, or a guess from recent days if there are any. */
static struct eaten eaten_on(const double *kcal, size_t day) {
    if (!isnan(kcal[day])) {
        return (struct eaten){.known = true, .kcal = kcal[day]};
    }
    struct sum sum = {0};
    int logged = 0, latest = 0;
    for (int ago = 1; ago <= 28 && (size_t)ago <= day; ago++) {
        if (!isnan(kcal[day - ago])) {
            add(&sum, kcal[day - ago]);
            logged++;
            latest = latest ? latest : ago;
        }
    }
    /* After a week without food logged, they may well not be eating as they were. */
    if (!logged || latest > 7) {
        return (struct eaten){.known = false, .sd = UNKNOWN_DAY_SD};
    }
    return (struct eaten){
        .known = true,
        .kcal = added_up(sum) / logged,
        /* Missed days in a row tend to be off in the same direction, as on a holiday.
           With this, n of them are n times as uncertain as one. */
        .sd = MISSED_DAY_SD * sqrt(2 * latest - 1),
        /* The fewer days they log, the less there is to show what's usual for them.
           Without this, TDEE was far out for made-up people who logged three days a
           week or fewer. Squaring it helped them without losing as much for people who
           skip weekends. */
        .unlogged = square(logged / 28.0),
    };
}

static struct miss miss_by(const struct filter *now, const double shows[PARTS],
                           double kg, double noise_sd) {
    struct miss miss = {.kg = kg - dot(shows, now->state)};
    for (int i = 0; i < PARTS; i++) {
        miss.seen[i] = dot(shows, now->spread[i]);
    }
    miss.variance = dot(shows, miss.seen) + square(noise_sd);
    return miss;
}

/* Shares out the surprise in a weigh-in by how unsure we are of each part. */
static void weigh(struct filter *now, struct miss miss) {
    for (int i = 0; i < PARTS; i++) {
        double share = miss.seen[i] / miss.variance;
        now->state[i] += share * miss.kg;
        for (int j = 0; j < PARTS; j++) {
            now->spread[i][j] -= share * miss.seen[j];
        }
    }
}

static void carry(double values[PARTS], struct eaten eaten,
                  const struct tl_settings *settings) {
    values[WATER] *= settings->water_fade;
    /* With no idea what they ate, a change in weight says nothing about TDEE. */
    if (eaten.known) {
        values[WEIGHT] +=
            (eaten.unlogged * values[UNLOGGED] - values[TDEE]) / KCAL_PER_KG;
        values[TDEE] += values[CLIMB];
        values[CLIMB] *= settings->climb_fade;
    }
}

static void next_day(struct filter *now, struct eaten eaten,
                     const struct tl_settings *settings) {
    carry(now->state, eaten, settings);
    for (int i = 0; i < PARTS; i++) {
        carry(now->spread[i], eaten, settings);
    }
    double carried[PARTS][PARTS];
    for (int i = 0; i < PARTS; i++) {
        for (int j = 0; j < PARTS; j++) {
            carried[i][j] = now->spread[j][i];
        }
        carry(carried[i], eaten, settings);
    }
    memcpy(now->spread, carried, sizeof carried);

    now->spread[WEIGHT][WEIGHT] += square(0.02) + square(eaten.sd / KCAL_PER_KG);
    now->spread[WATER][WATER] +=
        square(settings->water_sd) * (1 - square(settings->water_fade));
    now->spread[TDEE][TDEE] += square(settings->drift_sd);
    if (eaten.known) {
        now->state[WEIGHT] += eaten.kcal / KCAL_PER_KG;
        now->spread[CLIMB][CLIMB] += square(settings->climb_sd);
    }
}

int tl_follow(const double *weight_kg, const double *kcal, size_t days, double guess,
              const struct tl_settings *settings, size_t *offset, size_t *count,
              struct tl_day *found) {
    if (!usable(weight_kg, kcal, days, guess, settings)) {
        return TL_REFUSED;
    }
    size_t first = 0, last = days - 1;
    while (isnan(weight_kg[first])) {
        first++;
    }
    while (isnan(weight_kg[last])) {
        last--;
    }
    double guess_sd = 500, first_water_sd = settings->water_sd;
    if (isnan(guess)) {
        guess = first_week(kcal, days);
        guess_sd = 1000;
        first_water_sd = fmax(first_water_sd, settings->unguessed_water_sd);
    }

    /* What they've eaten lately, as if everyone was at maintenance before. Food from
       before the first weigh-in shows how much water has already gone. */
    double lately = guess;
    for (size_t day = first > 28 ? first - 28 : 0; day < first; day++) {
        if (!isnan(kcal[day])) {
            lately += (kcal[day] - lately) / FOOD_WATER_DAYS;
        }
    }
    /* The same, but of the `unlogged` part of each day. */
    double lately_unlogged = 0;

    double food_water = settings->food_water * (lately - guess) / 1000;
    struct filter now = {
        .state = {[WEIGHT] = weight_kg[first] - food_water,
                  [TDEE] = guess,
                  [PER_1000] = settings->food_water},
    };
    const double unsure[PARTS] = {
        [WEIGHT] = 100,
        [WATER] = first_water_sd,
        [TDEE] = guess_sd,
        [CLIMB] = settings->first_climb_sd,
        [PER_1000] = settings->food_water_sd,
        [UNLOGGED] = settings->unlogged_sd,
    };
    for (int i = 0; i < PARTS; i++) {
        now.spread[i][i] = square(unsure[i]);
    }

    /* The last weigh-in, if it was set aside. */
    double held = NAN;
    double smooth_water = 0, smooth_food_water = food_water;
    for (size_t day = first; day <= last; day++) {
        /* What each part adds to the scale. Unlogged food brings water too. */
        const double shows[PARTS] = {
            [WEIGHT] = 1,
            [WATER] = 1,
            [PER_1000] = (lately - guess) / 1000,
            [UNLOGGED] = now.state[PER_1000] * lately_unlogged / 1000,
        };
        struct miss miss = {.kg = NAN, .variance = NAN};
        bool aside = false;
        if (!isnan(weight_kg[day])) {
            miss = miss_by(&now, shows, weight_kg[day], settings->noise_sd);
            if (fabs(weight_kg[day] - held) < fabs(miss.kg)) {
                /* The weight really has moved: with a new scale, say. The spread now
                   covers the whole jump, so this one is never set aside. */
                now.spread[WEIGHT][WEIGHT] += square(miss.kg);
                miss = miss_by(&now, shows, weight_kg[day], settings->noise_sd);
            }
            aside = fabs(miss.kg) / sqrt(miss.variance) > SET_ASIDE_SD;
            if (!aside) {
                weigh(&now, miss);
            }
            held = aside ? weight_kg[day] : NAN;
        }

        food_water = now.state[PER_1000] * shows[PER_1000] +
                     now.state[UNLOGGED] * shows[UNLOGGED];
        smooth_water += WATER_SHARE * (now.state[WATER] - smooth_water);
        smooth_food_water += WATER_SHARE * (food_water - smooth_food_water);
        struct eaten eaten = eaten_on(kcal, day);
        found[day - first] = (struct tl_day){
            .trend_kg = now.state[WEIGHT] + smooth_water + smooth_food_water,
            .tdee = now.state[TDEE],
            .tdee_sd = sqrt(now.spread[TDEE][TDEE]),
            .food_water_kg = smooth_food_water,
            .unlogged_kcal = eaten.unlogged * now.state[UNLOGGED],
            .miss_kg = miss.kg,
            .miss_variance = miss.variance,
            .set_aside = aside,
        };
        next_day(&now, eaten, settings);
        if (eaten.known) {
            lately += (eaten.kcal - lately) / FOOD_WATER_DAYS;
            lately_unlogged += (eaten.unlogged - lately_unlogged) / FOOD_WATER_DAYS;
        }
    }
    *offset = first;
    *count = last - first + 1;
    return TL_OK;
}
