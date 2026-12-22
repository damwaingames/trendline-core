from collections.abc import Sequence
from typing import Final, TypedDict

TL_FORMULA_NOT_CHOSEN: Final[int]
TL_FORMULA_HIGHER: Final[int]
TL_FORMULA_MIDWAY: Final[int]
TL_FORMULA_LOWER: Final[int]
TL_PHASE_NOT_CHOSEN: Final[int]
TL_PHASE_CUTTING: Final[int]
TL_PHASE_MAINTENANCE: Final[int]
TL_PHASE_BULKING: Final[int]
TL_LIMIT_NONE: Final[int]
TL_LIMIT_CAP: Final[int]
TL_LIMIT_RESULTS: Final[int]
TL_LIMIT_TOO_FAST: Final[int]
TL_LIMIT_FLOOR: Final[int]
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

class SavedWeek(TypedDict):
    start: int
    since: int
    kcal: int
    days: Sequence[int]
    phase: int
    rate: float
    floor: float

class Plan(TypedDict):
    target: int
    limit: int
    without: int
    days: list[int]

def tl_split(*, kcal: int, extra: Sequence[float]) -> list[int]:
    """Share out a week's calories so that they still average kcal a day.

    extra is how many each day gets on top of a plain day. Bad input raises a
    ValueError.
    """

def tl_week_due(
    *,
    today: int,
    has_tdee: bool,
    phase: int,
    rate: float,
    calorie_floor: float,
    extra: Sequence[float],
    saved: SavedWeek | None,
) -> int | None:
    """The day that new targets' week starts, or None if it isn't time for any.

    saved is the week that today is in, or else the latest one given, even if it starts
    after today. NaN is a rate or floor that isn't set.
    Bad input raises a ValueError.
    """

def tl_plan_week(
    *,
    first_day: int,
    trend_kg: Sequence[float],
    food_water_kg: Sequence[float],
    kcal: Sequence[float],
    tdee: float,
    today: int,
    start: int,
    phase: int,
    rate: float,
    calorie_floor: float,
    extra: Sequence[float],
    given_start: Sequence[int],
    given_kcal: Sequence[int],
    given_phase: Sequence[int],
    replaces: Sequence[int],
) -> Plan:
    """A week's target, and the rule that set it.

    trend_kg, food_water_kg and tdee are from tl_follow. replaces is the week's days if
    it already had a target, or empty. given_start has to be in date order. NaN is a day
    with no food logged, or a rate or floor that isn't set. Bad input raises a
    ValueError.
    """

def tl_weeks_cutting(
    *,
    first_weigh_in: int,
    break_first: Sequence[int],
    break_last: Sequence[int],
    given_start: Sequence[int],
    given_phase: Sequence[int],
    today: int,
) -> int:
    """Full weeks since the last break or other phase, or since the first weigh-in.

    Breaks and weeks have to be in date order. Breaks can't overlap. Bad input
    raises a ValueError.
    """

def tl_eats_more_unlogged(
    *,
    first_day: int,
    unlogged_kcal: Sequence[float],
    kcal: Sequence[float],
    given_start: Sequence[int],
    given_since: Sequence[int],
    start: int,
    since: int,
) -> bool:
    """Whether to mention that they seem to eat much more on days they don't log.

    Both lists carry on to the day before since. unlogged_kcal is from tl_follow, which
    stops at the last weigh-in, so it's NaN after that. NaN in kcal is a day with no
    food logged. given_start has to be in date order. Bad input raises a ValueError.
    """
