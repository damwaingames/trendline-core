import math

import pytest
from factories import CUTTING, EATS_MORE, GOALS, LEAN_MASS, MACROS, PLAN, SPLIT, TODAY
from trendline_core import (
    tl_eats_more_unlogged,
    tl_goals,
    tl_lean_mass,
    tl_macros,
    tl_plan_week,
    tl_split,
    tl_weeks_cutting,
)

JUST_OVER_0 = math.nextafter(0, 1)
MOST = math.nextafter(math.inf, 0)
UNDER_100 = math.nextafter(100, 0)
GIVEN = PLAN | {"given_start": [TODAY - 7], "given_kcal": [2000], "given_phase": [1]}


@pytest.mark.parametrize(
    ("function", "given", "name", "lowest", "highest"),
    [
        pytest.param(tl_split, SPLIT, "kcal", -(10**9), 10**9, id="target"),
        pytest.param(tl_split, SPLIT, "extra", 0.0, 1e6, id="extra"),
        pytest.param(tl_plan_week, PLAN, "rate", JUST_OVER_0, 100.0, id="rate"),
        pytest.param(
            tl_plan_week, PLAN, "calorie_floor", JUST_OVER_0, 1e6, id="calorie_floor"
        ),
        pytest.param(tl_plan_week, PLAN, "tdee", -1e7, 1e7, id="tdee"),
        pytest.param(tl_plan_week, PLAN, "trend_kg", -1e5, 1e5, id="trend_kg"),
        pytest.param(
            tl_plan_week, PLAN, "food_water_kg", -1e5, 1e5, id="food_water_kg"
        ),
        pytest.param(tl_plan_week, PLAN, "kcal", 0.0, 1e6, id="kcal"),
        pytest.param(tl_plan_week, PLAN, "phase", 0, 3, id="phase"),
        pytest.param(
            tl_plan_week, GIVEN, "given_kcal", -(10**9), 10**9, id="given_kcal"
        ),
        pytest.param(tl_plan_week, GIVEN, "given_phase", 0, 3, id="given_phase"),
        pytest.param(
            tl_weeks_cutting, CUTTING, "today", -3_000_000, 3_000_000, id="day"
        ),
        pytest.param(
            tl_eats_more_unlogged,
            EATS_MORE,
            "unlogged_kcal",
            -MOST,
            MOST,
            id="unlogged_kcal",
        ),
        pytest.param(
            tl_lean_mass,
            LEAN_MASS,
            "first_day",
            -3_000_000,
            3_000_000,
            id="lean-first_day",
        ),
        pytest.param(
            tl_lean_mass, LEAN_MASS, "today", -3_000_000, 3_000_000, id="lean-today"
        ),
        pytest.param(
            tl_lean_mass,
            LEAN_MASS,
            "reading_day",
            -3_000_000,
            3_000_000,
            id="reading_day",
        ),
        pytest.param(
            tl_lean_mass, LEAN_MASS, "reading_method", 1, 3, id="reading_method"
        ),
        pytest.param(
            tl_lean_mass, LEAN_MASS, "trend_kg", -MOST, MOST, id="lean-trend_kg"
        ),
        pytest.param(
            tl_lean_mass, LEAN_MASS, "lean_loss", JUST_OVER_0, UNDER_100, id="lean_loss"
        ),
        pytest.param(
            tl_lean_mass, LEAN_MASS, "reading_low", JUST_OVER_0, 30.0, id="reading_low"
        ),
        pytest.param(
            tl_lean_mass, LEAN_MASS, "reading_high", 30.0, UNDER_100, id="reading_high"
        ),
        pytest.param(tl_goals, GOALS, "weight_kg", -MOST, MOST, id="weight_kg"),
        pytest.param(
            tl_goals,
            GOALS,
            "goal_weight_kg",
            JUST_OVER_0,
            math.nextafter(700, 0),
            id="goal_weight_kg",
        ),
        pytest.param(tl_goals, GOALS, "goal_bmi", JUST_OVER_0, MOST, id="goal_bmi"),
        pytest.param(
            tl_goals,
            GOALS,
            "height_cm",
            JUST_OVER_0,
            math.nextafter(500, 0),
            id="height_cm",
        ),
        pytest.param(
            tl_goals, GOALS, "goal_body_fat", JUST_OVER_0, UNDER_100, id="goal_body_fat"
        ),
        pytest.param(tl_goals, GOALS, "lean_kg", -MOST, MOST, id="lean_kg"),
        pytest.param(tl_goals, GOALS, "lean_share", 0.0, 1.0, id="lean_share"),
        pytest.param(tl_macros, MACROS, "kcal", -MOST, MOST, id="macros-kcal"),
        pytest.param(tl_macros, MACROS, "per_kg", -MOST, MOST, id="per_kg"),
        pytest.param(tl_macros, MACROS, "protein", JUST_OVER_0, MOST, id="protein"),
        pytest.param(tl_macros, MACROS, "fat_floor", 0.0, MOST, id="fat_floor"),
    ],
)
def test_limits(function, given, name, lowest, highest):
    def answer(value):
        usual = given[name]
        every = [value] * len(usual) if isinstance(usual, list) else value
        return function(**given | {name: every})

    for limit, way in ((lowest, -1), (highest, 1)):
        answer(limit)
        whole = isinstance(limit, int)
        past = limit + way if whole else math.nextafter(limit, way * math.inf)
        with pytest.raises(ValueError):
            answer(past)
