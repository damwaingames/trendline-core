#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "trendline_core.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    struct {
        double weight_kg, height_cm, age, activity;
        int formula;
    } given;
    if (size < sizeof given) {
        return -1;
    }
    memcpy(&given, data, sizeof given);
    const double untouched = -12345;
    double tdee = untouched;
    int found = tl_formula_tdee(given.weight_kg, given.height_cm, given.age,
                                given.activity, given.formula, &tdee);
    if (found == TL_OK ? isnan(tdee) : tdee != untouched) {
        abort();
    }
    if (found != TL_OK && found != TL_NOT_ENOUGH && found != TL_REFUSED) {
        abort();
    }
    return 0;
}
