import math
from typing import Any

import pytest
from factories import GOALS, LEAN_MASS
from trendline_core import tl_goals, tl_lean_mass


@pytest.mark.parametrize(
    "missing",
    [
        pytest.param({"reading_low": [math.nan]}, id="low"),
        pytest.param({"reading_high": [math.nan]}, id="high"),
    ],
)
def test_ignores_a_reading_with_only_one_end(missing):
    assert tl_lean_mass(**LEAN_MASS)
    assert tl_lean_mass(**LEAN_MASS | missing) is None


@pytest.mark.parametrize(
    ("function", "given"),
    [
        pytest.param(tl_lean_mass, LEAN_MASS | {"trend_kg": []}, id="no-weigh-ins"),
        pytest.param(
            tl_goals, GOALS | {"goal_body_fat": [math.nan, 25]}, id="no-low-goal"
        ),
        pytest.param(
            tl_goals, GOALS | {"goal_body_fat": [20, math.nan]}, id="no-high-goal"
        ),
        pytest.param(tl_goals, GOALS | {"lean_kg": [math.nan] * 4}, id="no-lean-kg"),
        pytest.param(
            tl_goals, GOALS | {"lean_share": [math.nan] * 4}, id="no-lean-share"
        ),
    ],
)
def test_refuses_half_of_what_it_needs(function, given):
    with pytest.raises(ValueError):
        function(**given)


def test_bmi_goal_rounds_as_trendline_does():
    """It's 67.95 kg, which is just under that if the sums are in another order."""
    given: dict[str, Any] = GOALS | {"goal_bmi": 30.2, "height_cm": 150}
    goals = tl_goals(**given)
    assert goals
    assert f"{goals['low_kg'][1]:.1f}" == "68.0"
