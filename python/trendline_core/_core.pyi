from typing import Final

TL_FORMULA_NOT_CHOSEN: Final[int]
TL_FORMULA_HIGHER: Final[int]
TL_FORMULA_MIDWAY: Final[int]
TL_FORMULA_LOWER: Final[int]

def tl_formula_tdee(
    *, weight_kg: float, height_cm: float, age: float, activity: float, formula: int
) -> float | None:
    """A first guess at TDEE, in kcal a day, or None if there isn't enough to go on.

    NaN is anything that's missing. Bad input raises a ValueError.
    """
