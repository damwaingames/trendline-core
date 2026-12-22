import math
from typing import Any

import pytest
from trendline_core import (
    TL_LIMIT_NONE,
    TL_LIMIT_RESULTS,
    TL_PHASE_BULKING,
    TL_PHASE_CUTTING,
    TL_PHASE_MAINTENANCE,
    tl_eats_more_unlogged,
    tl_plan_week,
    tl_split,
    tl_weeks_cutting,
)

TODAY = 20200
CUTTING: dict[str, Any] = {
    "first_weigh_in": TODAY - 200,
    "break_first": [],
    "break_last": [],
    "given_start": [],
    "given_phase": [],
    "today": TODAY,
}
PLAN: dict[str, Any] = {
    "first_day": TODAY - 1,
    "trend_kg": [80],
    "food_water_kg": [0],
    "kcal": [2000],
    "tdee": 2500,
    "today": TODAY,
    "start": TODAY,
    "phase": TL_PHASE_CUTTING,
    "rate": 0.5,
    "calorie_floor": 1500,
    "extra": [0] * 7,
    "given_start": [],
    "given_kcal": [],
    "given_phase": [],
    "replaces": [],
}
EATS_MORE: dict[str, Any] = {
    "first_day": TODAY - 28,
    "unlogged_kcal": [400, 0, 0, 0, 0, 0, 0] * 4,
    "kcal": [math.nan, 2000, 2000, 2000, 2000, 2000, 2000] * 4,
    "given_start": [],
    "given_since": [],
    "start": TODAY,
    "since": TODAY,
}


@pytest.mark.parametrize(
    "bad",
    [
        pytest.param({"today": TODAY * 86_400_000}, id="milliseconds"),
        pytest.param(
            {"given_start": [TODAY * 86_400_000], "given_phase": [1]},
            id="milliseconds-in-a-list",
        ),
        pytest.param(
            {"break_first": [20120, 20100], "break_last": [20130, 20110]},
            id="breaks-out-of-order",
        ),
        pytest.param(
            {"break_first": [20100, 20110], "break_last": [20110, 20120]},
            id="break-starts-the-day-another-ends",
        ),
        pytest.param(
            {"break_first": [20120, 20100], "break_last": [20130, 20150]},
            id="break-around-another",
        ),
    ],
)
def test_refuses_days_it_cant_use(bad):
    with pytest.raises(ValueError):
        tl_weeks_cutting(**CUTTING | bad)


@pytest.mark.parametrize(
    ("function", "given", "others"),
    [
        pytest.param(tl_weeks_cutting, CUTTING, {"given_phase": 1}, id="weeks_cutting"),
        pytest.param(
            tl_plan_week, PLAN, {"given_kcal": 2000, "given_phase": 1}, id="plan_week"
        ),
        pytest.param(
            tl_eats_more_unlogged, EATS_MORE, {"given_since": 20180}, id="eats_more"
        ),
    ],
)
def test_weeks_have_to_be_in_date_order(function, given, others):
    def weeks(*starts):
        lists = {name: [n] * len(starts) for name, n in others.items()}
        return function(**given | lists | {"given_start": starts})

    weeks(20180, 20190)
    for wrong in ((20190, 20180), (20180, 20180)):
        with pytest.raises(ValueError):
            weeks(*wrong)


JUST_OVER_0 = math.nextafter(0, 1)
MOST = math.nextafter(math.inf, 0)
SPLIT: dict[str, Any] = {"kcal": 2000, "extra": [0] * 7}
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


def test_only_cutting_follows_recent_results():
    """They ate 2000 a day and lost 0.4 kg a week, though their TDEE looks like 1650."""
    history: dict[str, Any] = PLAN | {
        "first_day": TODAY - 29,
        "trend_kg": [81.6 - 0.4 * day / 7 for day in range(29)],
        "food_water_kg": [0] * 29,
        "kcal": [2000] * 29,
        "tdee": 1650,
        "calorie_floor": 1000,
    }

    def plan(phase):
        found = tl_plan_week(**history | {"phase": phase})
        return found["target"], found["limit"]

    assert plan(TL_PHASE_CUTTING) == (2000, TL_LIMIT_RESULTS)
    assert plan(TL_PHASE_MAINTENANCE) == (1650, TL_LIMIT_NONE)
    # 0.5% of 80 kg a week, at 7700 kcal a kg.
    assert plan(TL_PHASE_BULKING) == (1650 + 440, TL_LIMIT_NONE)


def test_a_target_given_on_the_last_day_of_a_break_isnt_a_spell():
    given: dict[str, Any] = CUTTING | {
        "break_first": [TODAY - 100],
        "break_last": [TODAY - 87],
        "given_start": [TODAY - 87, TODAY - 73],
        "given_phase": [TL_PHASE_MAINTENANCE, TL_PHASE_CUTTING],
    }
    # From the day after the break.
    assert tl_weeks_cutting(**given) == 86 // 7


def test_food_logged_after_the_last_weigh_in_counts():
    """They last weighed in 7 days ago, so tl_follow has nothing for the 6 days since."""

    def mention(food):
        given: dict[str, Any] = EATS_MORE | {
            "unlogged_kcal": [*EATS_MORE["unlogged_kcal"][:22], *[math.nan] * 6],
            "kcal": [*EATS_MORE["kcal"][:22], food, *[math.nan] * 5],
        }
        return tl_eats_more_unlogged(**given)

    assert mention(2000)
    assert not mention(math.nan)
