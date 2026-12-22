#ifndef TRENDLINE_CORE_H
#define TRENDLINE_CORE_H

#include <stddef.h>

/* What every function returns. Outputs are only written with TL_OK. NaN is anything
   that's missing. */
enum {
    TL_REFUSED = -1,
    TL_NOT_ENOUGH = 0,
    TL_OK = 1,
};

/* The higher and lower ones are Mifflin-St Jeor's two, and midway is halfway between.
 */
enum {
    TL_FORMULA_NOT_CHOSEN = 0,
    TL_FORMULA_HIGHER = 1,
    TL_FORMULA_MIDWAY = 2,
    TL_FORMULA_LOWER = 3,
};

/* A first guess at TDEE, in kcal a day, for someone with no history. Only weight_kg is
   required, and has to be under 700. height_cm has to be under 500. All four are above
   0. */
int tl_formula_tdee(double weight_kg, double height_cm, double age, double activity,
                    int formula, double *tdee);

/* When to ask before saving an entry, in case it's a typo. TL_ASK_SD is how many
   standard deviations a weigh-in can be from what the trend expected: ask if miss_kg
   squared is more than TL_ASK_SD squared times miss_variance. Made-up people with no
   typos get asked about once in 1,700 weigh-ins. TL_ASK_KCAL is far more than a day's
   food, and the same for everyone, so it only ever asks about typing, and not about how
   much someone ate. */
enum {
    TL_ASK_SD = 4,
    TL_ASK_KCAL = 10000,
};

/* How tl_follow's model is set up. A fade is from 0 to 1, and is how much is left after
   a day. noise_sd has to be at least 0.1, and the rest at least 0. None can be over
   2,000. */
struct tl_settings {
    /* Water that comes and goes by itself, in kg. */
    double water_fade;
    double water_sd;
    /* At the start with no first guess, if it's more than water_sd. They may have just
       started eating less, with nothing to show it, so more of a change in weight could
       be water. */
    double unguessed_water_sd;
    /* How far a weigh-in is from true weight and water, in kg. */
    double noise_sd;
    /* How much TDEE moves in a day by itself, in kcal. */
    double drift_sd;
    /* For how fast TDEE is climbing or falling, in kcal a day. Without this, it lagged
       far behind for made-up people who got more active all through a cut. TDEE is most
       likely steady at first, so it starts out surer than it would become. */
    double first_climb_sd;
    double climb_fade;
    double climb_sd;
    /* The kg of water that comes with eating 1,000 kcal a day more, and goes with
       eating less. People differ a lot, so it's worked out for each of them. */
    double food_water;
    double food_water_sd;
    /* How much more or less than usual someone might eat on days they don't log, in
       kcal. It's worked out for each of them, so that it isn't mistaken for a change in
       TDEE. Only part of it is counted if they don't log often, so it can be more than
       they really eat. */
    double unlogged_sd;
};

/* The ones to use, unless you're trying others out. */
extern const struct tl_settings tl_usual_settings;

struct tl_day {
    /* True weight and its water, with the water smoothed. */
    double trend_kg;
    double tdee;
    double tdee_sd;
    /* How much of the trend is water that comes and goes with how much they eat,
       counted from what they'd hold if they ate as much as their first guess at TDEE.
     */
    double food_water_kg;
    /* How much more than usual they're assumed to have eaten, if it isn't logged. */
    double unlogged_kcal;
    /* How far that day's weigh-in was above what the model expected, and how uncertain
       that was. Both are NaN without a weigh-in. */
    double miss_kg;
    double miss_variance;
    /* 1 if the weigh-in wasn't used, as it was too far from the trend. */
    int set_aside;
};

/* The trend and TDEE for each day, using only what was logged by then. The first guess
   is the exception: without one, it's the average of their first 7 logged days of food,
   even if some are later on.

   weight_kg and kcal have a number for each day, and start on the first day with
   either. Weights are above 0 and under 700, and there has to be at least one. Calories
   are from 0 to a million. guess is a first guess at TDEE, such as tl_formula_tdee's,
   and can't be more than a million either way.

   found needs room for as many days as there are in weight_kg. It gets one for each day
   from the first weigh-in to the last. offset is how many days after the first day they
   start, and count is how many there are. */
int tl_follow(const double *weight_kg, const double *kcal, size_t days, double guess,
              const struct tl_settings *settings, size_t *offset, size_t *count,
              struct tl_day *found);

#endif
