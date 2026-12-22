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


@pytest.mark.parametrize(
    ("name", "lowest", "highest"),
    [
        pytest.param("kcal", 0, 1_000_000, id="kcal"),
        pytest.param("guess", -1_000_000, 1_000_000, id="guess"),
        pytest.param("water_fade", 0, 1, id="water_fade"),
        pytest.param("climb_fade", 0, 1, id="climb_fade"),
        pytest.param("noise_sd", 0.1, 2000, id="noise_sd"),
        pytest.param("water_sd", 0, 2000, id="water_sd"),
        pytest.param("unguessed_water_sd", 0, 2000, id="unguessed_water_sd"),
        pytest.param("drift_sd", 0, 2000, id="drift_sd"),
        pytest.param("first_climb_sd", 0, 2000, id="first_climb_sd"),
        pytest.param("climb_sd", 0, 2000, id="climb_sd"),
        pytest.param("food_water", 0, 2000, id="food_water"),
        pytest.param("food_water_sd", 0, 2000, id="food_water_sd"),
        pytest.param("unlogged_sd", 0, 2000, id="unlogged_sd"),
    ],
)
def test_limits(name, lowest, highest):
    def follow(value):
        given = {"kcal": 2500, "guess": 2500, name: value}
        return tl_follow([80], [given.pop("kcal")], **given)

    for limit, past in ((lowest, -math.inf), (highest, math.inf)):
        assert follow(limit)
        with pytest.raises(ValueError):
            follow(math.nextafter(limit, past))
