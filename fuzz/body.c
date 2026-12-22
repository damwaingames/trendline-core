#include "bytes.h"
#include "trendline_core.h"

/* For inputs that can't be missing. */
static double present(struct bytes *bytes, double usual) {
    double value = number(bytes, usual);
    return isnan(value) ? usual : value;
}

/* In order, as otherwise half would be refused. */
static void range(struct bytes *bytes, double usual, double ends[2]) {
    double one = present(bytes, usual), other = present(bytes, usual);
    ends[0] = fmin(one, other);
    ends[1] = fmax(one, other);
}

static int method(struct bytes *bytes) { return whole(bytes, 2, 1); }

static void lean_mass(struct bytes *bytes) {
    size_t days = some(bytes, 40), readings = some(bytes, 5);
    double *trend_kg = doubles(bytes, days, 80);
    for (size_t i = 0; i < days; i++) {
        trend_kg[i] = isnan(trend_kg[i]) ? 80 : trend_kg[i];
    }
    double lean_loss[2];
    range(bytes, 25, lean_loss);
    int *reading_day = wholes(bytes, readings, day);
    int *reading_method = wholes(bytes, readings, method);
    double *reading_scale = doubles(bytes, readings, 1);
    double *reading_low = doubles(bytes, readings, 25);
    double *reading_high = doubles(bytes, readings, 25);
    for (size_t i = 0; i < readings; i++) {
        reading_scale[i] = round(reading_scale[i]);
        reading_high[i] = fmin(reading_low[i] + reading_high[i], 99);
    }
    int first_day = day(bytes), today = day(bytes);
    struct tl_lean lean = {.used_method = UNTOUCHED};
    if (tl_lean_mass(first_day, trend_kg, days, today, lean_loss, (int)some(bytes, 3),
                     1, reading_day, reading_method, reading_scale, reading_low,
                     reading_high, readings, &lean) == TL_OK) {
        check(TL_METHOD_DEXA <= lean.used_method &&
              lean.used_method <= TL_METHOD_SCALE);
        check(lean.used_method != TL_METHOD_SCALE || lean.used_day == today);
        check(0 < lean.used_range[0] && lean.used_range[1] < 100);
        check(lean.range_kg[0] <= lean.range_kg[1]);
    } else {
        check(lean.used_method == UNTOUCHED);
    }
    free(reading_high);
    free(reading_low);
    free(reading_scale);
    free(reading_method);
    free(reading_day);
    free(trend_kg);
}

static void goals(struct bytes *bytes) {
    double goal_body_fat[2] = {NAN, NAN}, lean_kg[4], lean_share[4];
    if (some(bytes, 3)) {
        range(bytes, 40, goal_body_fat);
    }
    bool has_lean = some(bytes, 7);
    for (int i = 0; i < 4; i++) {
        lean_kg[i] = has_lean ? present(bytes, 55) : NAN;
        lean_share[i] = has_lean ? fmin(present(bytes, 0.4), 1) : NAN;
    }
    double low_kg[3], high_kg[3];
    int milestone[3] = {UNTOUCHED};
    if (tl_goals(present(bytes, 80), number(bytes, 70), number(bytes, 25),
                 number(bytes, 170), goal_body_fat, lean_kg, lean_share, low_kg,
                 high_kg, milestone) == TL_OK) {
        for (int i = 0; i < 3; i++) {
            check(isnan(low_kg[i]) ? isnan(high_kg[i]) && !milestone[i]
                                   : 0 <= low_kg[i] && low_kg[i] <= high_kg[i]);
        }
        check(isnan(high_kg[2]) || high_kg[2] <= 700);
        check(!milestone[2]);
    } else {
        check(milestone[0] == UNTOUCHED);
    }
}

static void macros(struct bytes *bytes) {
    double kcal = present(bytes, 2200), per_kg = present(bytes, 55), protein[2];
    range(bytes, 2, protein);
    double protein_g[2], fat_g = UNTOUCHED, carbs_g[2];
    if (tl_macros(kcal, per_kg, protein, fabs(number(bytes, 0.6)), protein_g, &fat_g,
                  carbs_g) == TL_OK) {
        check(0 <= carbs_g[0] && 0 <= carbs_g[1]);
        check(per_kg < 0 || carbs_g[0] <= carbs_g[1]);
        check(per_kg < 0 || (fat_g >= 0 && protein_g[0] <= protein_g[1]));
    } else {
        check(fat_g == UNTOUCHED);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static void (*const each[])(struct bytes *) = {lean_mass, goals, macros};
    struct bytes bytes = {data, size};
    each[some(&bytes, 2)](&bytes);
    return 0;
}
