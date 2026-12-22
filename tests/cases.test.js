// trendline's answers, which this library has to match. cases.txt says how it's laid out.
import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { describe, test } from "node:test";
import * as library from "trendline-core";

const wasm = new URL(import.meta.resolve("trendline-core/trendline_core.wasm"));
const core = await library.load(await WebAssembly.compile(await readFile(wasm)));

const ANSWERS = {
  tl_formula_tdee(given) {
    const single = Object.entries(given).map(([name, [n]]) => [name, n]);
    const tdee = core.tl_formula_tdee(Object.fromEntries(single));
    return tdee === null ? null : { tdee: [tdee] };
  },
  tl_follow({ weight_kg, kcal, ...rest }) {
    const single = Object.entries(rest).map(([name, [n]]) => [name, n]);
    const found = core.tl_follow({ weight_kg, kcal, ...Object.fromEntries(single) });
    return {
      ...found,
      offset: [found.offset],
      set_aside: found.set_aside.map(Number),
    };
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
  const skip = !(functionName in core) && "isn't written yet";
  describe(functionName, { skip }, () => {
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

test("constants match the C header", async () => {
  const header = await readFile(
    new URL("../c/trendline_core.h", import.meta.url),
    "utf8",
  );
  const constants = Object.entries(library).filter(([name]) => name.startsWith("TL_"));
  assert.notEqual(constants.length, 0);
  for (const [name, value] of constants) {
    assert.match(header, new RegExp(`\\b${name} = ${value},`));
  }
});
