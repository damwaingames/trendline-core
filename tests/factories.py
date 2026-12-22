"""Usual inputs for each function, for tests to change one or two of."""

import math
from typing import Any

from trendline_core import TL_METHOD_DEXA, TL_PHASE_CUTTING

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
SPLIT: dict[str, Any] = {"kcal": 2000, "extra": [0] * 7}
LEAN_MASS: dict[str, Any] = {
    "first_day": TODAY - 2,
    "trend_kg": [82, 81, 80],
    "today": TODAY,
    "lean_loss": [20, 25],
    "use_scale": True,
    "scale": 1,
    "reading_day": [TODAY],
    "reading_method": [TL_METHOD_DEXA],
    "reading_scale": [math.nan],
    "reading_low": [30],
    "reading_high": [30],
}
GOALS: dict[str, Any] = {
    "weight_kg": 80,
    "goal_weight_kg": 70,
    "goal_bmi": 22,
    "height_cm": 170,
    "goal_body_fat": [20, 25],
    "lean_kg": [56] * 4,
    "lean_share": [0.2, 0.25] * 2,
}
MACROS: dict[str, Any] = {
    "kcal": 2000,
    "per_kg": 56,
    "protein": [1.8, 2],
    "fat_floor": 0.6,
}
