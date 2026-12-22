#include "shared.h"
#include "trendline_core.h"

#include <limits.h>
#include <math.h>
#include <stdbool.h>

/* To the nearest even number from halfway, as Python does. */
static int rounded(double value) { return (int)nearbyint(value); }

/* Kcal a day, from one week to the next. */
static const int MOST_CHANGE = 150;

/* Shares of the target rate. From the first, it counts as met, so calories aren't cut
   below what was eaten. It's under 1 so that small wobbles in the trend don't flip the
   calories. Past the second, the loss is clearly too fast, so they go up to slow it. */
static const double ON_TARGET = 0.9;
static const double TOO_FAST = 1.2;

/* In kcal a day, on days they don't log. */
static const double MUCH_MORE = 300;

/* Far more than any real date, but few enough that sums of them fit in an int. */
static bool usable_days(const int *days, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (!within(-3e6, days[i], 3e6)) {
            return false;
        }
    }
    return true;
}

static bool usable_phases(const int *phases, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (phases[i] < TL_PHASE_NOT_CHOSEN || phases[i] > TL_PHASE_BULKING) {
            return false;
        }
    }
    return true;
}

/* Extra calories for each day of a week. */
static bool usable_extra(const double extra[7]) {
    for (int i = 0; i < 7; i++) {
        if (!within(0, extra[i], 1e6)) {
            return false;
        }
    }
    return true;
}

static bool usable_target(int kcal) { return within(-1e9, kcal, 1e9); }

static bool usable_settings(int phase, double rate, double calorie_floor,
                            const double extra[7]) {
    return usable_phases(&phase, 1) && usable_extra(extra) &&
           (isnan(rate) || (rate > 0 && rate <= 100)) &&
           (isnan(calorie_floor) || (calorie_floor > 0 && calorie_floor <= 1e6));
}

static int larger(int one, int other) { return one > other ? one : other; }

static double average(const double numbers[7]) {
    struct sum sum = {0};
    for (int i = 0; i < 7; i++) {
        add(&sum, numbers[i]);
    }
    return added_up(sum) / 7;
}

static void share_out(int kcal, const double extra[7], int days[7]) {
    double plain = kcal - average(extra);
    for (int i = 0; i < 7; i++) {
        days[i] = rounded(plain + extra[i]);
    }
}

int tl_split(int kcal, const double extra[7], int days[7]) {
    if (!usable_extra(extra) || !usable_target(kcal)) {
        return TL_REFUSED;
    }
    share_out(kcal, extra, days);
    return TL_OK;
}

/* The kg a week to gain, or to lose if it's negative. */
static double pace(int phase, double rate, double trend_kg) {
    int direction = (phase == TL_PHASE_BULKING) - (phase == TL_PHASE_CUTTING);
    return isnan(rate) ? 0 : direction * rate / 100 * trend_kg;
}

struct results {
    int kcal;
    int limit;
};

/* The least to eat after a cut that all but met its rate, and why. That's what was
   eaten over the last 4 weeks, or more if the loss was clearly too fast. `highest` is
   the most that the weekly cap allows, or 0 without one.

   The TDEE estimate can lag behind, so what someone ate and lost is better evidence,
   and can overrule it. */
static struct results recent_results(int first_day, const double *trend_kg,
                                     const double *food_water_kg, const double *kcal,
                                     size_t days, int today, double target,
                                     int highest) {
    const struct results none = {0, TL_LIMIT_NONE};
    if (days < 29 || (double)first_day + (double)(days - 1) < today - 7) {
        return none;
    }
    size_t now = days - 1, then = days - 29;
    struct sum eaten = {0};
    int logged = 0;
    for (size_t day = then; day < now; day++) {
        if (!isnan(kcal[day])) {
            add(&eaten, kcal[day]);
            logged++;
        }
    }
    /* Only water that went because they're eating less. What comes back is too
       uncertain to count as extra loss. */
    double water = fmin(0, food_water_kg[now] - food_water_kg[then]);
    double weekly = (trend_kg[now] - trend_kg[then] - water) / 4;
    if (logged < 14 || weekly > ON_TARGET * target) {
        return none;
    }
    double average = added_up(eaten) / logged;
    int averaged = rounded(average);
    if (weekly < TOO_FAST * target) {
        int enough = rounded(average + (target - weekly) * KCAL_PER_KG / 7);
        int most = highest ? highest : averaged + MOST_CHANGE;
        int raised = enough < most ? enough : most;
        if (raised > averaged) {
            return (struct results){raised, TL_LIMIT_TOO_FAST};
        }
    }
    return (struct results){averaged, TL_LIMIT_RESULTS};
}

int tl_plan_week(int first_day, const double *trend_kg, const double *food_water_kg,
                 const double *kcal, size_t days, double tdee, int today, int start,
                 int phase, double rate, double calorie_floor, const double extra[7],
                 const int *given_start, const int *given_kcal, const int *given_phase,
                 size_t given, const int *replaces, size_t replaced,
                 struct tl_plan *plan) {
    if (!days || !usable_kcal(kcal, days) || !within(-1e7, tdee, 1e7) ||
        !usable_settings(phase, rate, calorie_floor, extra) ||
        !usable_days(&first_day, 1) || !usable_days(&today, 1) ||
        !usable_days(&start, 1) || !usable_days(given_start, given) ||
        !usable_phases(given_phase, given)) {
        return TL_REFUSED;
    }
    for (size_t day = 0; day < days; day++) {
        if (!within(-1e5, trend_kg[day], 1e5) ||
            !within(-1e5, food_water_kg[day], 1e5)) {
            return TL_REFUSED;
        }
    }
    bool again = false;
    for (size_t i = 0; i < given; i++) {
        if (!usable_target(given_kcal[i])) {
            return TL_REFUSED;
        }
        again = again || given_start[i] == start;
    }
    if (replaced != (again ? 7 : 0)) {
        return TL_REFUSED;
    }
    double target = pace(phase, rate, trend_kg[days - 1]);
    int wanted = rounded(tdee + target * KCAL_PER_KG / 7);
    int capped = wanted, highest = 0;
    size_t before = given;
    for (size_t i = 0; i < given; i++) {
        if (given_start[i] < start &&
            (before == given || given_start[i] > given_start[before])) {
            before = i;
        }
    }
    if (before < given && given_phase[before] == phase) {
        int weeks = (start - given_start[before]) / 7;
        int most = MOST_CHANGE * larger(1, weeks);
        int lowest = given_kcal[before] - most;
        highest = given_kcal[before] + most;
        capped = wanted < lowest ? lowest : wanted > highest ? highest : wanted;
    }
    /* The floor is for the plainest day, so the average has to sit above it. */
    double plainest = extra[0];
    for (int i = 1; i < 7; i++) {
        plainest = fmin(plainest, extra[i]);
    }
    int least =
        rounded((isnan(calorie_floor) ? 0 : calorie_floor) + average(extra) - plainest);
    struct results recent = {0, TL_LIMIT_NONE};
    if (phase == TL_PHASE_CUTTING) {
        recent = recent_results(first_day, trend_kg, food_water_kg, kcal, days, today,
                                target, highest);
    }
    if (larger(capped, recent.kcal) < least) {
        plan->target = least;
        plan->limit = TL_LIMIT_FLOOR;
        plan->without = larger(capped, recent.kcal);
    } else if (capped < recent.kcal) {
        plan->target = recent.kcal;
        plan->limit = recent.limit;
        plan->without = larger(capped, least);
    } else if (capped != wanted) {
        plan->target = capped;
        plan->limit = TL_LIMIT_CAP;
        plan->without = larger(larger(wanted, recent.kcal), least);
    } else {
        plan->target = wanted;
        plan->limit = TL_LIMIT_NONE;
        plan->without = wanted;
    }
    share_out(plan->target, extra, plan->days);
    /* If they're being given again partway through, the days that have gone keep the
       calories they had. */
    for (size_t i = 0; i < replaced && start + (int)i < today; i++) {
        plan->days[i] = replaces[i];
    }
    return TL_OK;
}

static bool same(double one, double other) {
    return one == other || (isnan(one) && isnan(other));
}

/* The phase, rate, floor or extra calories aren't what they were. Maintenance has no
   rate. */
static bool outdated(const struct tl_saved_week *saved, int phase, double rate,
                     double calorie_floor, const double extra[7]) {
    int days[7];
    share_out(saved->kcal, extra, days);
    for (int i = 0; i < 7; i++) {
        if (saved->start + i >= saved->since && days[i] != saved->days[i]) {
            return true;
        }
    }
    return saved->phase != phase || !same(saved->floor, calorie_floor) ||
           !same(saved->rate, phase == TL_PHASE_MAINTENANCE ? NAN : rate);
}

int tl_week_due(int today, int has_tdee, int phase, double rate, double calorie_floor,
                const double extra[7], const struct tl_saved_week *saved, int *due,
                int *start) {
    if (!usable_days(&today, 1) ||
        !usable_settings(phase, rate, calorie_floor, extra) ||
        (saved && (!usable_days(&saved->start, 1) || !usable_days(&saved->since, 1) ||
                   !usable_target(saved->kcal) || !usable_phases(&saved->phase, 1)))) {
        return TL_REFUSED;
    }
    bool cutting = phase == TL_PHASE_CUTTING, bulking = phase == TL_PHASE_BULKING;
    if (!has_tdee || phase == TL_PHASE_NOT_CHOSEN ||
        (cutting && isnan(calorie_floor)) || ((cutting || bulking) && isnan(rate))) {
        *due = 0;
        return TL_OK;
    }
    bool on_now = saved && saved->start <= today && today - saved->start < 7;
    *due = !on_now || outdated(saved, phase, rate, calorie_floor, extra);
    if (*due) {
        bool again = saved && today - saved->start < 7 && saved->phase == phase;
        *start = again ? saved->start : today;
    }
    return TL_OK;
}

static bool in_a_break(int day, const int *break_first, const int *break_last,
                       size_t breaks) {
    for (size_t i = 0; i < breaks; i++) {
        if (break_first[i] <= day && day <= break_last[i]) {
            return true;
        }
    }
    return false;
}

int tl_weeks_cutting(int first_weigh_in, const int *break_first, const int *break_last,
                     size_t breaks, const int *given_start, const int *given_phase,
                     size_t given, int today, int *weeks) {
    if (!usable_days(&first_weigh_in, 1) || !usable_days(break_first, breaks) ||
        !usable_days(break_last, breaks) || !usable_days(given_start, given) ||
        !usable_phases(given_phase, given) || !usable_days(&today, 1)) {
        return TL_REFUSED;
    }
    for (size_t i = 0; i < breaks; i++) {
        if (break_last[i] < break_first[i]) {
            return TL_REFUSED;
        }
        for (size_t j = 0; j < i; j++) {
            if (break_first[i] <= break_last[j] && break_first[j] <= break_last[i]) {
                return TL_REFUSED;
            }
        }
    }
    int since = INT_MIN;
    for (size_t i = 0; i < breaks; i++) {
        if (break_last[i] < today && break_last[i] >= since) {
            since = break_last[i] + 1;
        }
    }
    /* Go through each spell of cutting or not, up to today, which counts as cutting.
       The weeks can be in any order. */
    int day = INT_MIN, left = 0, spells = 0;
    bool cutting = true;
    while (day < today) {
        int next = today;
        bool cut = true;
        for (size_t i = 0; i < given; i++) {
            if (day < given_start[i] && given_start[i] < next &&
                !in_a_break(given_start[i], break_first, break_last, breaks)) {
                next = given_start[i];
                cut = given_phase[i] == TL_PHASE_CUTTING;
            }
        }
        day = next;
        if (spells > 0 && cut == cutting) {
            continue;
        }
        /* After a cutting target, a spell in another phase only counts if it lasted a
           week. */
        if (spells > 0 && cut && (spells == 1 || day - left >= 7) && day > since) {
            since = day;
        }
        left = day;
        cutting = cut;
        spells++;
    }
    if (since == INT_MIN) {
        since = first_weigh_in;
    }
    *weeks = (int)floor((today - since) / 7.0);
    return TL_OK;
}

/* Whether they seem to eat much more on days they don't log, in each of the 4 weeks
   before a day. Fewer could be an illness or a holiday. */
static bool much_more(int day, int first_day, const double *unlogged_kcal,
                      const double *kcal, size_t days) {
    /* They have to have logged some food in the last week, in case they're ill now. */
    bool logged = false;
    for (int week = 0; week < 4; week++) {
        struct sum sum = {0};
        int unlogged = 0;
        for (int ago = 7 * week + 1; ago <= 7 * week + 7; ago++) {
            int at = day - ago - first_day;
            if (at < 0 || (size_t)at >= days) {
                continue;
            }
            logged = logged || !isnan(kcal[at]);
            if (!isnan(unlogged_kcal[at]) && unlogged_kcal[at] != 0) {
                add(&sum, unlogged_kcal[at]);
                unlogged++;
            }
        }
        if (!logged || !unlogged || added_up(sum) / unlogged < MUCH_MORE) {
            return false;
        }
    }
    return true;
}

int tl_eats_more_unlogged(int first_day, const double *unlogged_kcal,
                          const double *kcal, size_t days, const int *given_start,
                          const int *given_since, size_t given, int start, int since,
                          int *mention) {
    if (!usable_days(&first_day, 1) || !usable_days(given_start, given) ||
        !usable_days(given_since, given) || !usable_days(&start, 1) ||
        !usable_days(&since, 1) || !usable_kcal(kcal, days)) {
        return TL_REFUSED;
    }
    for (size_t day = 0; day < days; day++) {
        if (isinf(unlogged_kcal[day])) {
            return TL_REFUSED;
        }
    }
    *mention = much_more(since, first_day, unlogged_kcal, kcal, days);
    /* Don't mention it if it was already true for targets given in those 4 weeks. */
    for (size_t i = 0; i < given; i++) {
        int before = start - given_start[i];
        if (0 < before && before <= 28 &&
            much_more(given_since[i], first_day, unlogged_kcal, kcal, days)) {
            *mention = 0;
        }
    }
    return TL_OK;
}
