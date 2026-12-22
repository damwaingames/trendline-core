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

enum {
    TL_PHASE_NOT_CHOSEN = 0,
    TL_PHASE_CUTTING = 1,
    TL_PHASE_MAINTENANCE = 2,
    TL_PHASE_BULKING = 3,
};

/* The rule that set a week's target, if it wasn't just the TDEE and the rate. */
enum {
    TL_LIMIT_NONE = 0,
    TL_LIMIT_CAP = 1,
    TL_LIMIT_RESULTS = 2,
    TL_LIMIT_TOO_FAST = 3,
    TL_LIMIT_FLOOR = 4,
};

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

/* The functions below are for a week's calories.

   A day is a whole number, counted from any date, as long as it's always the same one.
   It can't be more than 3 million either way. extra is how many calories each day of a
   week gets on top of a plain day, from 0 to a million.

   phase is one of TL_PHASE_*. rate is the % of body weight to lose or gain a week,
   above 0 and up to 100. calorie_floor is the least to eat on a plain day, above 0 and
   up to a million. Either is NaN if it isn't set. Targets are whole calories, and can't
   be more than a billion either way.

   given_* are for each week that already has a target: the day it starts, the target
   and the phase then. They have to be in date order, with no week twice. */

/* Shares out a week's calories so that they still average kcal a day. */
int tl_split(int kcal, const double extra[7], int days[7]);

/* A week that already has a target. */
struct tl_saved_week {
    /* rate and calorie_floor from when it was given. rate is NaN for maintenance. */
    double rate;
    double floor;
    int start;
    /* The day its target was given. It's later than start if it was given again partway
       through. */
    int since;
    int kcal;
    int phase;
    int days[7];
};

/* Whether it's time for new targets, and which day their week starts. It's time if the
   last week is over, or if the phase, rate, floor or extra calories have changed since.
   It never is if a setting they need is missing, or has_tdee is 0.

   has_tdee is 1 if there's a weigh-in, and either food or a first guess at TDEE. saved
   is the week that today is in, or else the latest one given, even if it starts after
   today. It's NULL if there aren't any. extra is for its days.

   start is only written if due is 1. If it's the saved week's start, they're being
   given again partway through. */
int tl_week_due(int today, int has_tdee, int phase, double rate, double calorie_floor,
                const double extra[7], const struct tl_saved_week *saved, int *due,
                int *start);

struct tl_plan {
    int target;
    /* The rule that set it: one of TL_LIMIT_*. */
    int limit;
    /* What the target would be without that limit, but with the others. */
    int without;
    /* Each day's calories, with its extra ones. */
    int days[7];
};

/* A week's target. start is the day the week starts, and extra is for its days.

   trend_kg and food_water_kg are from tl_follow, and tdee is its latest. They start on
   first_day, as does kcal, and there has to be at least one day. kcal is what was
   logged, from 0 to a million, or NaN. The weights can't be more than 100,000 either
   way, or tdee more than 10 million.

   If start is one of given_start, the week is being given again, and replaces is the 7
   days it had. The days before today keep theirs. Otherwise, replaced is 0. */
int tl_plan_week(int first_day, const double *trend_kg, const double *food_water_kg,
                 const double *kcal, size_t days, double tdee, int today, int start,
                 int phase, double rate, double calorie_floor, const double extra[7],
                 const int *given_start, const int *given_kcal, const int *given_phase,
                 size_t given, const int *replaces, size_t replaced,
                 struct tl_plan *plan);

/* Full weeks of cutting since the last break or other phase, or since the first
   weigh-in. A break is from break_first to break_last, counting both. They have to be
   in date order, and none can overlap. */
int tl_weeks_cutting(int first_weigh_in, const int *break_first, const int *break_last,
                     size_t breaks, const int *given_start, const int *given_phase,
                     size_t given, int today, int *weeks);

/* Whether to mention that they seem to eat much more on days they don't log. mention is
   1 if it looked that way in each of the 4 weeks before since, unless it already did
   for a target given in the 4 weeks before start.

   unlogged_kcal is from tl_follow, and 0 for a day they logged. kcal is what was
   logged, from 0 to a million, or NaN. Both start on first_day and carry on to the day
   before since. tl_follow stops at the last weigh-in, so unlogged_kcal is NaN after
   that, but food logged since then still counts.

   start and since are for the week to mention it with, and given_since is the day each
   target was given. */
int tl_eats_more_unlogged(int first_day, const double *unlogged_kcal,
                          const double *kcal, size_t days, const int *given_start,
                          const int *given_since, size_t given, int start, int since,
                          int *mention);

/* How body fat was measured. */
enum {
    TL_METHOD_DEXA = 1,
    TL_METHOD_EYE = 2,
    TL_METHOD_SCALE = 3,
};

struct tl_lean {
    /* Lean mass now, and the share of weight lost or gained that's lean, from 0 to 1.
       They go through the low end of the reading, then the high one, and for each of
       them, the low end of lean_loss, then the high one. */
    double lean_kg[4];
    double lean_share[4];
    /* The least and the most of lean_kg, and halfway between those. */
    double range_kg[2];
    double middle_kg;
    /* The reading it was worked out from. For a scale's average, used_day is today. */
    double used_range[2];
    int used_day;
    int used_method;
};

/* Lean mass now, from the newest DEXA or estimate by eye, and how much their weight has
   changed since. If those are from the same day, the DEXA is used. If there aren't any
   and use_scale is 1, it's from the average of their scale's readings over the 7 days
   up to today. There isn't enough to go on without any of those.

   The newest DEXA or estimate is used even if it's after today, which only limits the
   scale's average. Leave out any reading you don't want used.

   trend_kg is from tl_follow. It starts on first_day, and there has to be at least one
   day. lean_loss is the least and the most of any weight lost or gained that's assumed
   to be lean, as a %. Days are as they are for tl_week_due.

   reading_* are for each body fat reading, in any order. reading_method is one of
   TL_METHOD_*. reading_low and reading_high are the ends of its range, as a %, and the
   reading is ignored if either is NaN. Every % is above 0 and under 100. reading_scale
   says which scale it's from, as a number of your choice, and only readings that match
   scale are used. NaN never matches, so a scale with no name needs a number too. */
int tl_lean_mass(int first_day, const double *trend_kg, size_t days, int today,
                 const double lean_loss[2], int use_scale, double scale,
                 const int *reading_day, const int *reading_method,
                 const double *reading_scale, const double *reading_low,
                 const double *reading_high, size_t readings, struct tl_lean *lean);

/* Each goal as a weight in kg: the goal weight, the goal BMI, then the goal body fat.
   The body fat goal is a range, and the others have the same number in low_kg and
   high_kg. A goal that isn't set, or can't be worked out, is NaN in both. There isn't
   enough to go on if they all are. milestone is 1 for a weight or BMI goal if there's a
   body fat goal too.

   weight_kg is the trend now, and lean_kg and lean_share are from tl_lean_mass, or all
   NaN if there's no lean mass yet. goal_weight_kg is under 700, and height_cm under
   500. goal_body_fat is the least and the most, as a %: both under 100, or both NaN.
   All of the goals and the height are above 0. */
int tl_goals(double weight_kg, double goal_weight_kg, double goal_bmi, double height_cm,
             const double goal_body_fat[2], const double lean_kg[4],
             const double lean_share[4], double low_kg[3], double high_kg[3],
             int milestone[3]);

/* Grams a day. Carbs get what's left of kcal after protein and fat, or 0 if that's
   less.

   per_kg is the kg that protein and fat go by: middle_kg from tl_lean_mass, or else
   the first number in low_kg from tl_goals that isn't NaN. protein is the least and the
   most a day for each of those kg, above 0, and fat_floor is the least fat, at least 0.
   None of them can be missing or infinite. */
int tl_macros(double kcal, double per_kg, const double protein[2], double fat_floor,
              double protein_g[2], double *fat_g, double carbs_g[2]);

#endif
