import math
from typing import Any

import pytest
from factories import CUTTING, EATS_MORE, PLAN, TODAY
from trendline_core import (
    TL_LIMIT_NONE,
    TL_LIMIT_RESULTS,
    TL_PHASE_BULKING,
    TL_PHASE_CUTTING,
    TL_PHASE_MAINTENANCE,
    tl_eats_more_unlogged,
    tl_plan_week,
    tl_week_due,
    tl_weeks_cutting,
)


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


def ate_2000(days, lost=0.4, **settings):
    """They lost that many kg a week, though their TDEE looks like 1650."""
    return {
        "first_day": TODAY - days,
        "trend_kg": [80 + lost * ago / 7 for ago in reversed(range(days))],
        "food_water_kg": [0] * days,
        "kcal": [2000] * days,
        "tdee": 1650,
        "calorie_floor": 1000,
        **settings,
    }


@pytest.mark.parametrize(
    ("given", "target", "limit"),
    [
        pytest.param(ate_2000(28), 1210, TL_LIMIT_NONE, id="28-days"),
        pytest.param(ate_2000(29), 2000, TL_LIMIT_RESULTS, id="29-days"),
        pytest.param(
            ate_2000(29, phase=TL_PHASE_MAINTENANCE),
            1650,
            TL_LIMIT_NONE,
            id="maintenance",
        ),
        pytest.param(
            ate_2000(29, phase=TL_PHASE_BULKING), 2090, TL_LIMIT_NONE, id="bulking"
        ),
        # It's too fast by 0.2 kcal a day.
        pytest.param(
            ate_2000(29, lost=0.0006, rate=0.0005),
            2000,
            TL_LIMIT_RESULTS,
            id="too-fast-by-less-than-a-calorie",
        ),
    ],
)
def test_recent_results(given, target, limit):
    plan = tl_plan_week(**PLAN | given)
    assert (plan["target"], plan["limit"]) == (target, limit)


@pytest.mark.parametrize(
    ("changed", "start"),
    [
        # Their extra calories have changed for the first day.
        pytest.param(
            {"start": TODAY - 3, "since": TODAY - 3, "days": [2100] + [2000] * 6},
            TODAY - 3,
            id="given-on-the-first-day",
        ),
        pytest.param(
            {"start": TODAY - 3, "since": TODAY - 2, "days": [2100] + [2000] * 6},
            None,
            id="given-the-day-after",
        ),
        pytest.param(
            {"start": TODAY + 1, "since": TODAY + 1}, TODAY + 1, id="starts-tomorrow"
        ),
        pytest.param(
            {"start": TODAY + 1, "since": TODAY + 1, "phase": TL_PHASE_MAINTENANCE},
            TODAY,
            id="starts-tomorrow-in-another-phase",
        ),
    ],
)
def test_week_due(changed, start):
    settings = {"phase": TL_PHASE_CUTTING, "rate": 0.5}
    saved: Any = settings | {"kcal": 2000, "days": [2000] * 7, "floor": 1500} | changed
    due = tl_week_due(
        today=TODAY,
        has_tdee=True,
        calorie_floor=1500,
        extra=[0] * 7,
        saved=saved,
        **settings,
    )
    assert due == start


@pytest.mark.parametrize(
    ("given", "weeks"),
    [
        # 86 days since the break.
        pytest.param(
            {
                "break_first": [TODAY - 100],
                "break_last": [TODAY - 87],
                "given_start": [TODAY - 87, TODAY - 73],
                "given_phase": [TL_PHASE_MAINTENANCE, TL_PHASE_CUTTING],
            },
            12,
            id="target-given-on-the-last-day-of-a-break",
        ),
        pytest.param(
            {
                "given_start": [TODAY - 60, TODAY - 7],
                "given_phase": [TL_PHASE_CUTTING, TL_PHASE_MAINTENANCE],
            },
            0,
            id="7-days-of-maintenance-up-to-today",
        ),
        # 200 days since the first weigh-in.
        pytest.param(
            {
                "given_start": [TODAY - 60, TODAY - 6],
                "given_phase": [TL_PHASE_CUTTING, TL_PHASE_MAINTENANCE],
            },
            28,
            id="6-days-of-maintenance-up-to-today",
        ),
        pytest.param(
            {"given_start": [TODAY], "given_phase": [TL_PHASE_MAINTENANCE]},
            28,
            id="maintenance-starts-today",
        ),
        pytest.param(
            {"first_weigh_in": TODAY + 1}, -1, id="first-weigh-in-is-tomorrow"
        ),
    ],
)
def test_weeks_cutting(given, weeks):
    assert tl_weeks_cutting(**CUTTING | given) == weeks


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
