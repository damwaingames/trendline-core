#include "trendline_core.h"

#include <math.h>
#include <stdbool.h>

static bool between(double low, double value, double high) {
    return low < value && value < high;
}

static bool missing_or_between(double low, double value, double high) {
    return isnan(value) || between(low, value, high);
}

int tl_formula_tdee(double weight_kg, double height_cm, double age, double activity,
                    int formula, double *tdee) {
    if (!between(0, weight_kg, 700) || !missing_or_between(0, height_cm, 500) ||
        !missing_or_between(0, age, INFINITY) ||
        !missing_or_between(0, activity, INFINITY) || formula < TL_FORMULA_NOT_CHOSEN ||
        formula > TL_FORMULA_LOWER) {
        return TL_REFUSED;
    }
    if (isnan(height_cm) || isnan(age) || isnan(activity) ||
        formula == TL_FORMULA_NOT_CHOSEN) {
        return TL_NOT_ENOUGH;
    }
    /* Mifflin-St Jeor's two published constants, and halfway between them. */
    static const double constants[] = {
        [TL_FORMULA_HIGHER] = 5,
        [TL_FORMULA_MIDWAY] = -78,
        [TL_FORMULA_LOWER] = -161,
    };
    double resting = 10 * weight_kg + 6.25 * height_cm - 5 * age + constants[formula];
    *tdee = resting * activity;
    return TL_OK;
}
