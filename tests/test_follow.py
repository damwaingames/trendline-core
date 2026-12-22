import math

import pytest
from trendline_core import tl_follow


def test_settings_are_trendlines_unless_given():
    history = (
        [82, 81.1, math.nan, 81.6, 80.9, 81.2],
        [2100, 2300, 1900, math.nan, 2200, 2000],
        math.nan,
    )
    usual = {
        "water_fade": 0.93,
        "water_sd": 1,
        "unguessed_water_sd": 1.5,
        "noise_sd": 0.5,
        "drift_sd": 10,
        "first_climb_sd": 1.5,
        "climb_fade": 0.995,
        "climb_sd": 0.35,
        "food_water": 1.5,
        "food_water_sd": 1.5,
        "unlogged_sd": 800,
    }
    # As text, because NaN never equals itself.
    assert str(tl_follow(*history)) == str(tl_follow(*history, **usual))


def test_refuses_lists_of_different_lengths():
    with pytest.raises(ValueError):
        tl_follow([80, 80.4, 80.2], [2500, 2400], 2500)
