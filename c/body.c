#include "shared.h"
#include "trendline_core.h"

#include <float.h>
#include <math.h>
#include <stdbool.h>

/* A low and a high end, both above 0 and below `limit`. */
static bool usable_range(const double range[2], double limit) {
    return between(0, range[0], limit) && between(0, range[1], limit) &&
           range[0] <= range[1];
}

int tl_lean_mass(int first_day, const double *trend_kg, size_t days, int today,
                 const double lean_loss[2], int use_scale, double scale,
                 const int *reading_day, const int *reading_method,
                 const double *reading_scale, const double *reading_low,
                 const double *reading_high, size_t readings, struct tl_lean *lean) {
    if (!days || !usable_days(&first_day, 1) || !usable_days(&today, 1) ||
        !usable_range(lean_loss, 100) || !usable_days(reading_day, readings)) {
        return TL_REFUSED;
    }
    for (size_t day = 0; day < days; day++) {
        if (!isfinite(trend_kg[day])) {
            return TL_REFUSED;
        }
    }
    size_t latest = readings;
    struct sum low = {0}, high = {0};
    int averaged = 0;
    for (size_t i = 0; i < readings; i++) {
        int day = reading_day[i], method = reading_method[i];
        if (method < TL_METHOD_DEXA || method > TL_METHOD_SCALE ||
            !missing_or_between(0, reading_low[i], 100) ||
            !missing_or_between(0, reading_high[i], 100) ||
            reading_low[i] > reading_high[i]) {
            return TL_REFUSED;
        }
        if (isnan(reading_low[i]) || isnan(reading_high[i])) {
            continue;
        }
        if (method == TL_METHOD_SCALE) {
            if (reading_scale[i] == scale && day <= today && today - day < 7) {
                add(&low, reading_low[i]);
                add(&high, reading_high[i]);
                averaged++;
            }
        } else if (latest == readings || day > reading_day[latest] ||
                   (day == reading_day[latest] && method < reading_method[latest])) {
            latest = i;
        }
    }
    if (latest < readings) {
        lean->used_day = reading_day[latest];
        lean->used_method = reading_method[latest];
        lean->used_range[0] = reading_low[latest];
        lean->used_range[1] = reading_high[latest];
    } else if (use_scale && averaged) {
        lean->used_day = today;
        lean->used_method = TL_METHOD_SCALE;
        lean->used_range[0] = added_up(low) / averaged;
        lean->used_range[1] = added_up(high) / averaged;
    } else {
        return TL_NOT_ENOUGH;
    }
    /* The trend on the day of the reading, or the nearest there is. */
    size_t place =
        lean->used_day > first_day ? (size_t)(lean->used_day - first_day) : 0;
    double then = trend_kg[place < days ? place : days - 1], now = trend_kg[days - 1];
    lean->range_kg[0] = INFINITY;
    lean->range_kg[1] = -INFINITY;
    for (int i = 0; i < 4; i++) {
        double fat = lean->used_range[i / 2] / 100, share = lean_loss[i % 2] / 100;
        double kg = then * (1 - fat) - share * (then - now);
        lean->lean_kg[i] = kg;
        lean->lean_share[i] = share;
        lean->range_kg[0] = fmin(lean->range_kg[0], kg);
        lean->range_kg[1] = fmax(lean->range_kg[1], kg);
    }
    lean->middle_kg = (lean->range_kg[0] + lean->range_kg[1]) / 2;
    return TL_OK;
}

/* The weights where body fat reaches the goal, following the lean mass from weight_kg.
   At each, what's left of the lean mass is all but the goal's fat: one number divided
   by another. Nothing is written if the goal is never reached. */
static void body_fat_goal(double weight_kg, const double goal_body_fat[2],
                          const double lean_kg[4], const double lean_share[4],
                          double *low_kg, double *high_kg) {
    double top[8], bottom[8];
    /* Gaining mostly lean weight can make both numbers negative. */
    double sign = -1;
    for (int i = 0; i < 8; i++) {
        double kg = lean_kg[i / 2], share = lean_share[i / 2];
        top[i] = kg - share * weight_kg;
        bottom[i] = 1 - goal_body_fat[i % 2] / 100 - share;
        if (!(bottom[i] < 0)) {
            sign = 1;
        }
    }
    double low = INFINITY, high = -INFINITY;
    for (int i = 0; i < 8; i++) {
        double over = sign * top[i], under = sign * bottom[i];
        /* Some goals are never reached, such as 75% fat when 25% of any gain is lean.
           Rounding can leave a tiny number where there should be 0. */
        if (!(over > 1e-9 && over < MAX_KG * under)) {
            return;
        }
        low = fmin(low, over / under);
        high = fmax(high, over / under);
    }
    *low_kg = low;
    *high_kg = high;
}

int tl_goals(double weight_kg, double goal_weight_kg, double goal_bmi, double height_cm,
             const double goal_body_fat[2], const double lean_kg[4],
             const double lean_share[4], double low_kg[3], double high_kg[3],
             int milestone[3]) {
    bool has_body_fat = !isnan(goal_body_fat[0]) || !isnan(goal_body_fat[1]);
    bool has_lean = false;
    for (int i = 0; i < 4; i++) {
        has_lean = has_lean || !isnan(lean_kg[i]) || !isnan(lean_share[i]);
    }
    if (!isfinite(weight_kg) || !missing_or_between(0, goal_weight_kg, MAX_KG) ||
        !missing_or_between(0, goal_bmi, INFINITY) ||
        !missing_or_between(0, height_cm, 500) ||
        (has_body_fat && !usable_range(goal_body_fat, 100))) {
        return TL_REFUSED;
    }
    for (int i = 0; has_lean && i < 4; i++) {
        if (!isfinite(lean_kg[i]) || !within(0, lean_share[i], 1)) {
            return TL_REFUSED;
        }
    }
    double metres = height_cm / 100;
    double low[3] = {goal_weight_kg, goal_bmi * (metres * metres), NAN};
    double high[3] = {low[0], low[1], NAN};
    if (has_body_fat && has_lean) {
        body_fat_goal(weight_kg, goal_body_fat, lean_kg, lean_share, &low[2], &high[2]);
    }
    if (isnan(low[0]) && isnan(low[1]) && isnan(low[2])) {
        return TL_NOT_ENOUGH;
    }
    for (int i = 0; i < 3; i++) {
        low_kg[i] = low[i];
        high_kg[i] = high[i];
        milestone[i] = has_body_fat && i < 2 && !isnan(low[i]);
    }
    return TL_OK;
}

int tl_macros(double kcal, double per_kg, const double protein[2], double fat_floor,
              double protein_g[2], double *fat_g, double carbs_g[2]) {
    if (!isfinite(kcal) || !isfinite(per_kg) || !usable_range(protein, INFINITY) ||
        !within(0, fat_floor, DBL_MAX)) {
        return TL_REFUSED;
    }
    *fat_g = fat_floor * per_kg;
    for (int i = 0; i < 2; i++) {
        protein_g[i] = protein[i] * per_kg;
        /* More protein means fewer carbs. */
        double left = (kcal - 4 * protein_g[i] - 9 * *fat_g) / 4;
        carbs_g[1 - i] = left > 0 ? left : 0;
    }
    return TL_OK;
}
