from collections.abc import Sequence
from typing import Final, TypedDict

TL_FORMULA_NOT_CHOSEN: Final[int]
TL_FORMULA_HIGHER: Final[int]
TL_FORMULA_MIDWAY: Final[int]
TL_FORMULA_LOWER: Final[int]
TL_ASK_SD: Final[int]
TL_ASK_KCAL: Final[int]

class Followed(TypedDict):
    offset: int
    trend_kg: list[float]
    tdee: list[float]
    tdee_sd: list[float]
    set_aside: list[bool]
    food_water_kg: list[float]
    unlogged_kcal: list[float]
    miss_kg: list[float]
    miss_variance: list[float]

def tl_formula_tdee(
    *, weight_kg: float, height_cm: float, age: float, activity: float, formula: int
) -> float | None:
    """A first guess at TDEE, in kcal a day, or None if there isn't enough to go on.

    NaN is anything that's missing. Bad input raises a ValueError.
    """

def tl_follow(
    weight_kg: Sequence[float],
    kcal: Sequence[float],
    guess: float,
    *,
    water_fade: float = ...,
    water_sd: float = ...,
    unguessed_water_sd: float = ...,
    noise_sd: float = ...,
    drift_sd: float = ...,
    first_climb_sd: float = ...,
    climb_fade: float = ...,
    climb_sd: float = ...,
    food_water: float = ...,
    food_water_sd: float = ...,
    unlogged_sd: float = ...,
) -> Followed:
    """The trend and TDEE for each day from the first weigh-in to the last.

    weight_kg and kcal are for the same days, and "offset" is how many of those come
    before the first weigh-in. NaN is anything that's missing. Bad input raises a
    ValueError. Leave the settings out unless you're trying others.
    """
