#ifndef TRENDLINE_CORE_H
#define TRENDLINE_CORE_H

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

#endif
