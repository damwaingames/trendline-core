const REFUSED = -1;
const NOT_ENOUGH = 0;

export const TL_FORMULA_NOT_CHOSEN = 0;
export const TL_FORMULA_HIGHER = 1;
export const TL_FORMULA_MIDWAY = 2;
export const TL_FORMULA_LOWER = 3;

export const TL_PHASE_NOT_CHOSEN = 0;
export const TL_PHASE_CUTTING = 1;
export const TL_PHASE_MAINTENANCE = 2;
export const TL_PHASE_BULKING = 3;

export const TL_LIMIT_NONE = 0;
export const TL_LIMIT_CAP = 1;
export const TL_LIMIT_RESULTS = 2;
export const TL_LIMIT_TOO_FAST = 3;
export const TL_LIMIT_FLOOR = 4;

export const TL_ASK_SD = 4;
export const TL_ASK_KCAL = 10000;

export type Formula =
  | typeof TL_FORMULA_NOT_CHOSEN
  | typeof TL_FORMULA_HIGHER
  | typeof TL_FORMULA_MIDWAY
  | typeof TL_FORMULA_LOWER;

export type Phase =
  | typeof TL_PHASE_NOT_CHOSEN
  | typeof TL_PHASE_CUTTING
  | typeof TL_PHASE_MAINTENANCE
  | typeof TL_PHASE_BULKING;

export type Limit =
  | typeof TL_LIMIT_NONE
  | typeof TL_LIMIT_CAP
  | typeof TL_LIMIT_RESULTS
  | typeof TL_LIMIT_TOO_FAST
  | typeof TL_LIMIT_FLOOR;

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

export interface SplitInputs {
  kcal: number;
  extra: ArrayLike<number>;
}

/** NaN is a rate or floor that isn't set. */
export interface SavedWeek {
  start: number;
  since: number;
  kcal: number;
  days: ArrayLike<number>;
  phase: Phase;
  rate: number;
  floor: number;
}

/** NaN is a rate or floor that isn't set. */
export interface WeekDueInputs {
  today: number;
  has_tdee: boolean;
  phase: Phase;
  rate: number;
  calorie_floor: number;
  extra: ArrayLike<number>;
  saved: SavedWeek | null;
}

/** NaN is a day with no food logged, or a rate or floor that isn't set. */
export interface PlanInputs {
  first_day: number;
  trend_kg: ArrayLike<number>;
  food_water_kg: ArrayLike<number>;
  kcal: ArrayLike<number>;
  tdee: number;
  today: number;
  start: number;
  phase: Phase;
  rate: number;
  calorie_floor: number;
  extra: ArrayLike<number>;
  given_start: ArrayLike<number>;
  given_kcal: ArrayLike<number>;
  given_phase: ArrayLike<Phase>;
  replaces: ArrayLike<number>;
}

export interface Plan {
  target: number;
  limit: Limit;
  without: number;
  days: number[];
}

export interface WeeksCuttingInputs {
  first_weigh_in: number;
  break_first: ArrayLike<number>;
  break_last: ArrayLike<number>;
  given_start: ArrayLike<number>;
  given_phase: ArrayLike<Phase>;
  today: number;
}

/** NaN in kcal is a day with no food logged. */
export interface EatsMoreInputs {
  first_day: number;
  unlogged_kcal: ArrayLike<number>;
  kcal: ArrayLike<number>;
  given_start: ArrayLike<number>;
  given_since: ArrayLike<number>;
  start: number;
  since: number;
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

  /**
   * Shares out a week's calories so that they still average kcal a day. extra is how many
   * each day gets on top of a plain day. This and the rest throw the same errors as
   * tl_follow, and a TypeError for a day or code that isn't whole.
   */
  tl_split(given: SplitInputs): number[];

  /**
   * The day that new targets' week starts, or null if it isn't time for any. saved is the
   * week that today is in, or else the latest one given, even if it starts after today.
   */
  tl_week_due(given: WeekDueInputs): number | null;

  /**
   * A week's target, and the rule that set it. trend_kg, food_water_kg and tdee are from
   * tl_follow. replaces is the week's days if it already had a target, or empty.
   * given_start has to be in date order.
   */
  tl_plan_week(given: PlanInputs): Plan;

  /**
   * Full weeks since the last break or other phase, or since the first weigh-in. Breaks
   * and weeks have to be in date order. Breaks can't overlap.
   */
  tl_weeks_cutting(given: WeeksCuttingInputs): number;

  /**
   * Whether to mention that they seem to eat much more on days they don't log.
   * Both lists carry on to the day before since. unlogged_kcal is from tl_follow, which
   * stops at the last weigh-in, so it's NaN after that. given_start has to be in date order.
   */
  tl_eats_more_unlogged(given: EatsMoreInputs): boolean;
}

type Input = number | Float64Array | Int32Array | null;

interface CompiledC {
  memory: WebAssembly.Memory;
  __heap_base: WebAssembly.Global<"i32">;
  tl_usual_settings: WebAssembly.Global<"i32">;
}

type CFunction = (...given: number[]) => number;

/**
 * WebAssembly would read null as 0, and JSON turns NaN into null, so a missing day would
 * count as eating nothing.
 */
function number(name: string, n: unknown): number {
  if (typeof n !== "number") {
    throw new TypeError(`${name} has to be a number`);
  }
  return n;
}

/** WebAssembly would cut the end off 1.5, and wrap anything too big for C's 32-bit ints. */
function whole(name: string, n: unknown): number {
  if (!Number.isInteger(n)) {
    throw new TypeError(`${name} has to be a whole number`);
  }
  if (n !== ((n as number) | 0)) {
    throw new RangeError(`${name} is too big`);
  }
  return n as number;
}

type Given = Record<string, unknown>;
type Lists = Record<string, ArrayLike<number>>;

const numbers = (given: Given) =>
  Object.entries(given).map(([name, n]) => number(name, n));
const wholes = (given: Given) =>
  Object.entries(given).map(([name, n]) => whole(name, n));

function checked(length: number, lists: Lists, check: typeof number) {
  return Object.entries(lists).map(([name, list]) => {
    if (list.length !== length) {
      throw new RangeError(`${name} needs ${length} numbers`);
    }
    return Array.from(list, (n) => check(name, n));
  });
}

const doubles = (length: number, lists: Lists) =>
  checked(length, lists, number).map((list) => Float64Array.from(list));
const ints = (length: number, lists: Lists) =>
  checked(length, lists, whole).map((list) => Int32Array.from(list));

/** Takes the package's trendline_core.wasm, compiled. */
export async function load(wasm: WebAssembly.Module): Promise<TrendlineCore> {
  const { exports } = await WebAssembly.instantiate(wasm);
  const c = exports as unknown as CompiledC;
  const usual = new Float64Array(
    c.memory.buffer,
    c.tl_usual_settings.value,
    SETTINGS.length,
  ).slice();

  /**
   * Calls a C function with its arguments in order. C sees each array through a pointer,
   * and whatever it writes there is in the array afterwards. false is TL_NOT_ENOUGH.
   */
  function call(name: string, ...given: Input[]): boolean {
    // C never allocates, so everything from here on is free.
    let end = c.__heap_base.value;
    const arrays: [Uint8Array, number][] = [];
    const args = given.map((one) => {
      if (one === null || typeof one === "number") {
        return one ?? 0;
      }
      const at = end;
      arrays.push([new Uint8Array(one.buffer), at]);
      end += 8 * Math.ceil(one.byteLength / 8);
      return at;
    });
    const short = end - c.memory.buffer.byteLength;
    if (short > 0) {
      c.memory.grow(Math.ceil(short / 65536));
    }
    const memory = new Uint8Array(c.memory.buffer);
    for (const [array, at] of arrays) memory.set(array, at);
    const answer = (exports[name] as CFunction)(...args);
    if (answer === REFUSED) {
      throw new RangeError(`${name} can't use one of these numbers`);
    }
    for (const [array, at] of arrays) {
      array.set(memory.subarray(at, at + array.length));
    }
    return answer !== NOT_ENOUGH;
  }

  return {
    tl_formula_tdee({ weight_kg, height_cm, age, activity, formula }) {
      const tdee = new Float64Array(1);
      const enough = call(
        "tl_formula_tdee",
        ...numbers({ weight_kg, height_cm, age, activity }),
        ...wholes({ formula }),
        tdee,
      );
      return enough ? tdee[0] : null;
    },

    tl_follow({ weight_kg, kcal, guess, ...given }) {
      const settings = SETTINGS.map((name, i) =>
        given[name] === undefined ? usual[i] : number(name, given[name]),
      );
      const days = weight_kg.length;
      const offset = new Int32Array(1);
      const count = new Int32Array(1);
      // tl_day in C is 7 doubles, then set_aside, which is padded to 8 bytes.
      const found = new Float64Array(8 * days);
      call(
        "tl_follow",
        ...doubles(days, { weight_kg, kcal }),
        days,
        ...numbers({ guess }),
        Float64Array.from(settings),
        offset,
        count,
        found,
      );
      const each = Array.from({ length: count[0] }, (_, n) => n);
      const column = (field: number) => each.map((n) => found[8 * n + field]);
      const aside = new Int32Array(found.buffer);
      return {
        offset: offset[0],
        trend_kg: column(0),
        tdee: column(1),
        tdee_sd: column(2),
        set_aside: each.map((n) => aside[16 * n + 14] === 1),
        food_water_kg: column(3),
        unlogged_kcal: column(4),
        miss_kg: column(5),
        miss_variance: column(6),
      };
    },

    tl_split({ kcal, extra }) {
      const days = new Int32Array(7);
      call("tl_split", ...wholes({ kcal }), ...doubles(7, { extra }), days);
      return [...days];
    },

    tl_week_due({ today, has_tdee, phase, rate, calorie_floor, extra, saved }) {
      const due = new Int32Array(1);
      const start = new Int32Array(1);
      call(
        "tl_week_due",
        ...wholes({ today }),
        Number(has_tdee),
        ...wholes({ phase }),
        ...numbers({ rate, calorie_floor }),
        ...doubles(7, { extra }),
        saved ? savedWeek(saved) : null,
        due,
        start,
      );
      return due[0] ? start[0] : null;
    },

    tl_plan_week(given) {
      const { first_day, tdee, today, start, phase, rate, calorie_floor } = given;
      const { trend_kg, food_water_kg, kcal, extra } = given;
      const { given_start, given_kcal, given_phase, replaces } = given;
      const plan = new Int32Array(10);
      call(
        "tl_plan_week",
        ...wholes({ first_day }),
        ...doubles(kcal.length, { trend_kg, food_water_kg, kcal }),
        kcal.length,
        ...numbers({ tdee }),
        ...wholes({ today, start, phase }),
        ...numbers({ rate, calorie_floor }),
        ...doubles(7, { extra }),
        ...ints(given_start.length, { given_start, given_kcal, given_phase }),
        given_start.length,
        ...ints(replaces.length, { replaces }),
        replaces.length,
        plan,
      );
      const [target, limit, without, ...days] = plan;
      return { target, limit: limit as Limit, without, days };
    },

    tl_weeks_cutting(given) {
      const { first_weigh_in, today } = given;
      const { break_first, break_last, given_start, given_phase } = given;
      const weeks = new Int32Array(1);
      call(
        "tl_weeks_cutting",
        ...wholes({ first_weigh_in }),
        ...ints(break_first.length, { break_first, break_last }),
        break_first.length,
        ...ints(given_start.length, { given_start, given_phase }),
        given_start.length,
        ...wholes({ today }),
        weeks,
      );
      return weeks[0];
    },

    tl_eats_more_unlogged(given) {
      const { first_day, start, since } = given;
      const { unlogged_kcal, kcal, given_start, given_since } = given;
      const mention = new Int32Array(1);
      call(
        "tl_eats_more_unlogged",
        ...wholes({ first_day }),
        ...doubles(kcal.length, { unlogged_kcal, kcal }),
        kcal.length,
        ...ints(given_start.length, { given_start, given_since }),
        given_start.length,
        ...wholes({ start, since }),
        mention,
      );
      return mention[0] === 1;
    },
  };
}

/** tl_saved_week in C, which is 2 doubles, then 11 ints, padded to 8 bytes. */
function savedWeek({ start, since, kcal, phase, days, rate, floor }: SavedWeek) {
  const week = new Float64Array(8);
  week.set(numbers({ rate, floor }));
  const [whole] = ints(7, { days });
  new Int32Array(week.buffer).set(
    [...wholes({ start, since, kcal, phase }), ...whole],
    4,
  );
  return week;
}
