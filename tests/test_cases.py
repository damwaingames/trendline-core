"""trendline's answers, which this library has to match. cases.txt says how it's laid out."""

from pathlib import Path

import pytest
import trendline_core


def tl_formula_tdee(given):
    tdee = trendline_core.tl_formula_tdee(**{name: n for name, [n] in given.items()})
    return None if tdee is None else {"tdee": [tdee]}


def tl_follow(given):
    lists = ("weight_kg", "kcal")
    found = trendline_core.tl_follow(
        **{name: n if name in lists else n[0] for name, n in given.items()}
    )
    return found | {"offset": [found["offset"]]}


ANSWERS = {"tl_formula_tdee": tl_formula_tdee, "tl_follow": tl_follow}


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
    if not hasattr(trendline_core, function):
        pytest.skip(f"{function} isn't written yet")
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
