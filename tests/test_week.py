import pytest
import trendline_core

CUTTING = {
    "first_weigh_in": 20000,
    "break_first": [],
    "break_last": [],
    "given_start": [],
    "given_phase": [],
    "today": 20200,
}


@pytest.mark.parametrize(
    "bad",
    [
        pytest.param(
            {"break_first": [20120, 20100], "break_last": [20130, 20150]},
            id="break-around-another",
        ),
        pytest.param({"today": 20200 * 86_400_000}, id="milliseconds"),
        pytest.param(
            {"given_start": [20100 * 86_400_000], "given_phase": [1]},
            id="milliseconds-in-a-list",
        ),
    ],
)
def test_refuses_days_it_cant_use(bad):
    with pytest.raises(ValueError):
        trendline_core.tl_weeks_cutting(**CUTTING | bad)
