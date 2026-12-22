import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { test } from "node:test";
import { load } from "trendline-core";

const wasm = new URL(import.meta.resolve("trendline-core/trendline_core.wasm"));
const core = await load(await WebAssembly.compile(await readFile(wasm)));

test("settings are trendline's unless given", () => {
  const history = {
    weight_kg: [82, 81.1, NaN, 81.6, 80.9, 81.2],
    kcal: [2100, 2300, 1900, NaN, 2200, 2000],
    guess: NaN,
  };
  const usual = {
    water_fade: 0.93,
    water_sd: 1,
    unguessed_water_sd: 1.5,
    noise_sd: 0.5,
    drift_sd: 10,
    first_climb_sd: 1.5,
    climb_fade: 0.995,
    climb_sd: 0.35,
    food_water: 1.5,
    food_water_sd: 1.5,
    unlogged_sd: 800,
  };
  assert.deepEqual(core.tl_follow(history), core.tl_follow({ ...history, ...usual }));
  assert.deepEqual(
    core.tl_follow({ ...history, noise_sd: 0.7 }),
    core.tl_follow({ ...history, ...usual, noise_sd: 0.7 }),
  );
});

test("refuses lists of different lengths", () => {
  assert.throws(
    () => core.tl_follow({ weight_kg: [80, 80.4], kcal: [2500], guess: 2500 }),
    RangeError,
  );
});

test("follows someone steady for six years", () => {
  const days = 2192;
  const found = core.tl_follow({
    weight_kg: Array(days).fill(80),
    kcal: Array(days).fill(2500),
    guess: 2500,
  });
  assert.deepEqual(found.trend_kg.map(Math.round), Array(days).fill(80));
  assert.deepEqual(found.tdee.map(Math.round), Array(days).fill(2500));
});
