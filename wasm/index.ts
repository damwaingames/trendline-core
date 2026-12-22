const REFUSED = -1;
const NOT_ENOUGH = 0;

export const TL_FORMULA_NOT_CHOSEN = 0;
export const TL_FORMULA_HIGHER = 1;
export const TL_FORMULA_MIDWAY = 2;
export const TL_FORMULA_LOWER = 3;

export const TL_ASK_SD = 4;
export const TL_ASK_KCAL = 10000;

export type Formula =
  | typeof TL_FORMULA_NOT_CHOSEN
  | typeof TL_FORMULA_HIGHER
  | typeof TL_FORMULA_MIDWAY
  | typeof TL_FORMULA_LOWER;

/** NaN is anything that's missing. */
export interface FormulaInputs {
  weight_kg: number;
  height_cm: number;
  age: number;
  activity: number;
  formula: Formula;
}

/** The fields of tl_settings in C, in order. */
const SETTINGS = [
  "water_fade",
  "water_sd",
  "unguessed_water_sd",
  "noise_sd",
  "drift_sd",
  "first_climb_sd",
  "climb_fade",
  "climb_sd",
  "food_water",
  "food_water_sd",
  "unlogged_sd",
] as const;

export type Settings = Record<(typeof SETTINGS)[number], number>;

/** NaN is anything that's missing. Leave the settings out unless you're trying others. */
export interface FollowInputs extends Partial<Settings> {
  weight_kg: ArrayLike<number>;
  kcal: ArrayLike<number>;
  guess: number;
}

export interface Followed {
  offset: number;
  trend_kg: number[];
  tdee: number[];
  tdee_sd: number[];
  set_aside: boolean[];
  food_water_kg: number[];
  unlogged_kcal: number[];
  miss_kg: number[];
  miss_variance: number[];
}

export interface TrendlineCore {
  /**
   * null if there isn't enough to go on. Throws a RangeError for bad input, or a
   * TypeError for anything that isn't a number, such as null.
   */
  tl_formula_tdee(given: FormulaInputs): number | null;

  /**
   * The trend and TDEE for each day from the first weigh-in to the last. weight_kg and
   * kcal are for the same days, and offset is how many of those come before the first
   * weigh-in. Throws a RangeError for bad input, or a TypeError for anything that isn't
   * a number, such as null.
   */
  tl_follow(given: FollowInputs): Followed;
}

interface CompiledC {
  memory: WebAssembly.Memory;
  __heap_base: WebAssembly.Global<"i32">;
  tl_usual_settings: WebAssembly.Global<"i32">;
  tl_formula_tdee(
    weight_kg: number,
    height_cm: number,
    age: number,
    activity: number,
    formula: number,
    tdee: number,
  ): number;
  tl_follow(
    weight_kg: number,
    kcal: number,
    days: number,
    guess: number,
    settings: number,
    offset: number,
    count: number,
    found: number,
  ): number;
}

/**
 * WebAssembly would read null as 0, and JSON turns NaN into null, so a missing day would
 * count as eating nothing.
 */
function needNumbers(
  functionName: string,
  singles: Record<string, unknown>,
  lists: Record<string, ArrayLike<unknown>> = {},
) {
  const wrapped = Object.entries(singles).map(([name, n]) => [name, [n]] as const);
  for (const [name, numbers] of [...wrapped, ...Object.entries(lists)]) {
    if (Array.from(numbers).some((n) => typeof n !== "number")) {
      throw new TypeError(`${functionName} needs numbers for ${name}`);
    }
  }
}

/** Takes the package's trendline_core.wasm, compiled. */
export async function load(wasm: WebAssembly.Module): Promise<TrendlineCore> {
  const { exports } = await WebAssembly.instantiate(wasm);
  const c = exports as unknown as CompiledC;
  // C never allocates, so everything from here on is free for its inputs and outputs.
  const free = c.__heap_base.value;
  const usual = new Float64Array(
    c.memory.buffer,
    c.tl_usual_settings.value,
    SETTINGS.length,
  ).slice();

  return {
    tl_formula_tdee({ weight_kg, height_cm, age, activity, formula }) {
      needNumbers("tl_formula_tdee", { weight_kg, height_cm, age, activity, formula });
      const found = c.tl_formula_tdee(
        weight_kg,
        height_cm,
        age,
        activity,
        formula,
        free,
      );
      if (found === REFUSED) {
        throw new RangeError("tl_formula_tdee can't use one of these numbers");
      }
      if (found === NOT_ENOUGH) {
        return null;
      }
      return new DataView(c.memory.buffer).getFloat64(free, true);
    },

    tl_follow({ weight_kg, kcal, guess, ...given }) {
      const settings = Object.fromEntries(
        SETTINGS.map((name, i) => [
          name,
          given[name] === undefined ? usual[i] : given[name],
        ]),
      );
      needNumbers("tl_follow", { guess, ...settings }, { weight_kg, kcal });
      const days = weight_kg.length;
      if (kcal.length !== days) {
        throw new RangeError("tl_follow needs weight_kg and kcal for the same days");
      }
      const offsetAt = free + 8 * SETTINGS.length;
      const countAt = offsetAt + 4;
      const weightsAt = countAt + 4;
      const kcalAt = weightsAt + 8 * days;
      const foundAt = kcalAt + 8 * days;

      const short = foundAt + 64 * days - c.memory.buffer.byteLength;
      if (short > 0) {
        c.memory.grow(Math.ceil(short / 65536));
      }
      const doubles = new Float64Array(c.memory.buffer);
      const integers = new Int32Array(c.memory.buffer);
      doubles.set(Object.values(settings), free / 8);
      doubles.set(weight_kg, weightsAt / 8);
      doubles.set(kcal, kcalAt / 8);
      const answer = c.tl_follow(
        weightsAt,
        kcalAt,
        days,
        guess,
        free,
        offsetAt,
        countAt,
        foundAt,
      );
      if (answer === REFUSED) {
        throw new RangeError("tl_follow can't use one of these numbers");
      }
      // tl_day in C is 7 doubles, then set_aside, which is padded to 8 bytes.
      const each = Array.from(
        { length: integers[countAt / 4] },
        (_, n) => foundAt / 8 + 8 * n,
      );
      const column = (field: number) => each.map((day) => doubles[day + field]);
      return {
        offset: integers[offsetAt / 4],
        trend_kg: column(0),
        tdee: column(1),
        tdee_sd: column(2),
        set_aside: each.map((day) => integers[2 * (day + 7)] === 1),
        food_water_kg: column(3),
        unlogged_kcal: column(4),
        miss_kg: column(5),
        miss_variance: column(6),
      };
    },
  };
}
