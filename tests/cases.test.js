// trendline's answers, which this library has to match. cases.txt says how it's laid out.
import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { describe, test } from "node:test";
import * as library from "trendline-core";

const wasm = new URL(import.meta.resolve("trendline-core/trendline_core.wasm"));
const core = await library.load(await WebAssembly.compile(await readFile(wasm)));

/** Single numbers on their own, apart from the ones that are lists. */
function unpacked(given, ...lists) {
  return Object.fromEntries(
    Object.entries(given).map(([name, n]) => [name, lists.includes(name) ? n : n[0]]),
  );
}

const ANSWERS = {
  tl_formula_tdee(given) {
    const tdee = core.tl_formula_tdee(unpacked(given));
    return tdee === null ? null : { tdee: [tdee] };
  },
  tl_follow(given) {
    const found = core.tl_follow(unpacked(given, "weight_kg", "kcal"));
    return {
      ...found,
      offset: [found.offset],
      set_aside: found.set_aside.map(Number),
    };
  },
  tl_week_due(given) {
    const saved = Object.fromEntries(
      Object.entries(given)
        .filter(([name]) => name.startsWith("saved_"))
        .map(([name, n]) => [name.replace("saved_", ""), n]),
    );
    const start = core.tl_week_due({
      ...unpacked(given, "extra"),
      has_tdee: given.has_tdee[0] === 1,
      saved: saved.start.length ? unpacked(saved, "days") : null,
    });
    return { due: [Number(start !== null)], start: [start ?? Number.NaN] };
  },
  tl_plan_week(given) {
    const history = ["trend_kg", "food_water_kg", "kcal"];
    const weeks = ["given_start", "given_kcal", "given_phase"];
    const lists = [...history, "extra", ...weeks, "replaces"];
    const { target, limit, without, days } = core.tl_plan_week(
      unpacked(given, ...lists),
    );
    return { target: [target], limit: [limit], without: [without], days };
  },
  tl_weeks_cutting(given) {
    const lists = ["break_first", "break_last", "given_start", "given_phase"];
    return { weeks: [core.tl_weeks_cutting(unpacked(given, ...lists))] };
  },
  tl_eats_more_unlogged(given) {
    const lists = ["unlogged_kcal", "kcal", "given_start", "given_since"];
    const mention = core.tl_eats_more_unlogged(unpacked(given, ...lists));
    return { mention: [Number(mention)] };
  },
  tl_split(given) {
    return { days: core.tl_split(unpacked(given, "extra")) };
  },
  tl_lean_mass({ use_scale, ...given }) {
    const readings = Object.keys(given).filter((name) => name.startsWith("reading_"));
    const found = core.tl_lean_mass({
      ...unpacked(given, "trend_kg", "lean_loss", ...readings),
      use_scale: use_scale[0] === 1,
    });
    return (
      found && {
        ...found,
        middle_kg: [found.middle_kg],
        used_day: [found.used_day],
        used_method: [found.used_method],
      }
    );
  },
  tl_goals(given) {
    const lists = ["goal_body_fat", "lean_kg", "lean_share"];
    const found = core.tl_goals(unpacked(given, ...lists));
    return found && { ...found, milestone: found.milestone.map(Number) };
  },
  tl_macros(given) {
    const found = core.tl_macros(unpacked(given, "protein"));
    return { ...found, fat_g: [found.fat_g] };
  },
};

function readCase(block) {
  const [[, functionName, who], ...lines] = block
    .split("\n")
    .map((line) => line.split(" "));
  const numbers = lines.map(([name, ...rest]) => [name, rest.map(Number)]);
  const at = numbers.findIndex(([name]) => name === "answer");
  return {
    functionName,
    who,
    given: Object.fromEntries(numbers.slice(0, at)),
    answer: numbers[at][1][0],
    outputs: Object.fromEntries(numbers.slice(at + 1)),
  };
}

function assertMatches(found, outputs) {
  assert.deepEqual(Object.keys(found), Object.keys(outputs));
  for (const [name, expected] of Object.entries(outputs)) {
    assert.equal(found[name].length, expected.length, name);
    expected.forEach((n, i) => {
      const off = Math.abs(found[name][i] - n);
      const matches =
        Object.is(found[name][i], n) || off <= 1e-9 * Math.max(1, Math.abs(n));
      assert.ok(matches, `${name} ${i} is ${found[name][i]}, not ${n}`);
    });
  }
}

const text = await readFile(new URL("cases.txt", import.meta.url), "utf8");
const cases = text.trimEnd().split("\n\n").slice(1).map(readCase);

for (const [functionName, group] of Map.groupBy(cases, (one) => one.functionName)) {
  describe(functionName, () => {
    for (const { who, given, answer, outputs } of group) {
      test(who, () => {
        if (answer === -1) {
          assert.throws(() => ANSWERS[functionName](given), RangeError);
        } else if (answer === 0) {
          assert.equal(ANSWERS[functionName](given), null);
        } else {
          assertMatches(ANSWERS[functionName](given), outputs);
        }
      });
    }
  });
}

// The inputs that are ints in C.
const WHOLE = {
  tl_formula_tdee: ["formula"],
  tl_week_due: [
    "today",
    "phase",
    "saved_start",
    "saved_since",
    "saved_kcal",
    "saved_days",
    "saved_phase",
  ],
  tl_plan_week: [
    "first_day",
    "today",
    "start",
    "phase",
    "given_start",
    "given_kcal",
    "given_phase",
    "replaces",
  ],
  tl_split: ["kcal"],
  tl_lean_mass: ["first_day", "today", "reading_day", "reading_method"],
  tl_weeks_cutting: [
    "first_weigh_in",
    "break_first",
    "break_last",
    "given_start",
    "given_phase",
    "today",
  ],
  tl_eats_more_unlogged: ["first_day", "given_start", "given_since", "start", "since"],
};

for (const functionName of Object.keys(ANSWERS)) {
  const usable = cases.filter((one) => one.functionName === functionName && one.answer);
  const booleans = ["has_tdee", "use_scale"];
  const names = Object.keys(usable[0].given).filter((name) => !booleans.includes(name));
  for (const name of names) {
    test(`${functionName} refuses a ${name} it can't read`, () => {
      const { given } = usable.find((one) => one.given[name].length > 0);
      const [n, ...rest] = given[name];
      const refuses = (bad, error) =>
        assert.throws(
          () => ANSWERS[functionName]({ ...given, [name]: [bad, ...rest] }),
          error,
        );
      refuses(null, TypeError);
      if (WHOLE[functionName]?.includes(name)) {
        refuses(n + 0.5, TypeError);
        // WebAssembly would wrap this round to n.
        refuses(n + 2 ** 32, RangeError);
      }
    });
  }
}

test("constants match the C header", async () => {
  const header = await readFile(
    new URL("../c/trendline_core.h", import.meta.url),
    "utf8",
  );
  const inC = Object.fromEntries(
    [...header.matchAll(/^ +(TL_[A-Z_]+)(?: = ([^,\s]+))?,?(?: \/\*.*)?$/gm)].map(
      ([, name, n]) => [name, Number(n)],
    ),
  );
  // JavaScript throws or returns null for these.
  const { TL_REFUSED, TL_NOT_ENOUGH, TL_OK, ...expected } = inC;
  assert.deepEqual([TL_REFUSED, TL_NOT_ENOUGH, TL_OK], [-1, 0, 1]);
  const constants = Object.entries(library).filter(([name]) => name.startsWith("TL_"));
  assert.deepEqual(Object.fromEntries(constants), expected);
});
