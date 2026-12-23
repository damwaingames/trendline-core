"""trendline's answers, which this library has to match. cases.txt says how it's laid out."""

import math
from pathlib import Path

import pytest
import trendline_core


def tl_formula_tdee(given):
    tdee = trendline_core.tl_formula_tdee(**{name: n for name, [n] in given.items()})
    return None if tdee is None else {"tdee": [tdee]}


def unpacked(given, *lists):
    """Single numbers on their own, apart from the ones that are lists."""
    return {name: n if name in lists else n[0] for name, n in given.items()}


def tl_follow(given):
    found = trendline_core.tl_follow(**unpacked(given, "weight_kg", "kcal"))
    return found | {"offset": [found["offset"]]}


def tl_week_due(given):
    saved = {
        name.removeprefix("saved_"): given.pop(name)
        for name in list(given)
        if name.startswith("saved_")
    }
    start = trendline_core.tl_week_due(
        **unpacked(given, "extra"),
        saved=unpacked(saved, "days") if saved["start"] else None,
    )
    return {"due": [start is not None], "start": [math.nan if start is None else start]}


def tl_weeks_cutting(given):
    lists = ("break_first", "break_last", "given_start", "given_phase")
    return {"weeks": [trendline_core.tl_weeks_cutting(**unpacked(given, *lists))]}


def tl_eats_more_unlogged(given):
    lists = ("unlogged_kcal", "kcal", "given_start", "given_since")
    return {
        "mention": [trendline_core.tl_eats_more_unlogged(**unpacked(given, *lists))]
    }


def tl_plan_week(given):
    history = ("trend_kg", "food_water_kg", "kcal")
    weeks = ("given_start", "given_kcal", "given_phase")
    lists = (*history, "extra", *weeks, "replaces")
    found = trendline_core.tl_plan_week(**unpacked(given, *lists))
    return {name: n if name == "days" else [n] for name, n in found.items()}


def tl_split(given):
    return {"days": trendline_core.tl_split(**unpacked(given, "extra"))}


def tl_lean_mass(given):
    readings = [name for name in given if name.startswith("reading_")]
    found = trendline_core.tl_lean_mass(
        **unpacked(given, "trend_kg", "lean_loss", *readings)
    )
    single = ("middle_kg", "used_day", "used_method")
    return found and {name: [n] if name in single else n for name, n in found.items()}


def tl_goals(given):
    lists = ("goal_body_fat", "lean_kg", "lean_share")
    return trendline_core.tl_goals(**unpacked(given, *lists))


def tl_macros(given):
    found = trendline_core.tl_macros(**unpacked(given, "protein"))
    return found | {"fat_g": [found["fat_g"]]}


ANSWERS = {
    "tl_formula_tdee": tl_formula_tdee,
    "tl_follow": tl_follow,
    "tl_goals": tl_goals,
    "tl_lean_mass": tl_lean_mass,
    "tl_macros": tl_macros,
    "tl_eats_more_unlogged": tl_eats_more_unlogged,
    "tl_plan_week": tl_plan_week,
    "tl_split": tl_split,
    "tl_week_due": tl_week_due,
    "tl_weeks_cutting": tl_weeks_cutting,
}


def number(text):
    """Whole numbers stay whole, as codes and days have to be."""
    return int(text) if text.removeprefix("-").isdigit() else float(text)


def cases():
    text = (Path(__file__).parent / "cases.txt").read_text()
    _, *blocks = text.rstrip().split("\n\n")
    for block in blocks:
        (_, function, who), *lines = (line.split(" ") for line in block.splitlines())
        numbers = [(name, [number(n) for n in rest]) for name, *rest in lines]
        at = [name for name, _ in numbers].index("answer")
        given, (_, [answer]), outputs = numbers[:at], numbers[at], numbers[at + 1 :]
        yield pytest.param(
            function, dict(given), answer, dict(outputs), id=f"{function}-{who}"
        )


@pytest.mark.parametrize(("function", "given", "answer", "outputs"), list(cases()))
def test_case(function, given, answer, outputs):
    if answer == -1:
        with pytest.raises(ValueError):
            ANSWERS[function](given)
    elif answer == 0:
        assert ANSWERS[function](given) is None
    else:
        assert ANSWERS[function](given) == {
            name: pytest.approx(numbers, rel=1e-9, abs=1e-9, nan_ok=True)
            for name, numbers in outputs.items()
        }


def test_every_code_appears():
    """And every function refuses something."""
    every = [case.values for case in cases()]

    def seen(name):
        lists = [(given | outputs).get(name, []) for _, given, _, outputs in every]
        return {code for codes in lists for code in codes}

    assert seen("limit") == {0, 1, 2, 3, 4}
    assert seen("phase") == seen("formula") == {0, 1, 2, 3}
    assert seen("used_method") == {1, 2, 3}
    assert seen("set_aside") == seen("due") == seen("mention") == {0, 1}
    assert {function for function, _, answer, _ in every if answer == -1} == set(
        ANSWERS
    )
