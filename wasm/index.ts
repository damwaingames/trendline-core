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

/** NaN is a day with no food logged. */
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
   */
  tl_plan_week(given: PlanInputs): Plan;

  /** Full weeks since the last break or other phase, or since the first weigh-in. */
  tl_weeks_cutting(given: WeeksCuttingInputs): number;

  /**
   * Whether to mention that they seem to eat much more on days they don't log.
   * unlogged_kcal is from tl_follow.
   */
  tl_eats_more_unlogged(given: EatsMoreInputs): boolean;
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
  tl_split(kcal: number, extra: number, days: number): number;
  tl_week_due(
    today: number,
    has_tdee: number,
    phase: number,
    rate: number,
    calorie_floor: number,
    extra: number,
    saved: number,
    due: number,
    start: number,
  ): number;
  tl_plan_week(
    first_day: number,
    trend_kg: number,
    food_water_kg: number,
    kcal: number,
    days: number,
    tdee: number,
    today: number,
    start: number,
    phase: number,
    rate: number,
    calorie_floor: number,
    extra: number,
    given_start: number,
    given_kcal: number,
    given_phase: number,
    given: number,
    replaces: number,
    replaced: number,
    plan: number,
  ): number;
  tl_weeks_cutting(
    first_weigh_in: number,
    break_first: number,
    break_last: number,
    breaks: number,
    given_start: number,
    given_phase: number,
    given: number,
    today: number,
    weeks: number,
  ): number;
  tl_eats_more_unlogged(
    first_day: number,
    unlogged_kcal: number,
    kcal: number,
    days: number,
    given_start: number,
    given_since: number,
    given: number,
    start: number,
    since: number,
    mention: number,
  ): number;
}

/**
 * WebAssembly would read null as 0, and JSON turns NaN into null, so a missing day would
 * count as eating nothing.
 */
function needNumbers(functionName: string, given: Record<string, unknown>) {
  for (const [name, n] of Object.entries(given)) {
    if (typeof n !== "number") {
      throw new TypeError(`${functionName} needs numbers for ${name}`);
    }
  }
}

/** WebAssembly would cut the end off 1.5, and wrap anything too big for C's 32-bit ints. */
function needWhole(functionName: string, given: Record<string, unknown>) {
  for (const [name, n] of Object.entries(given)) {
    if (!Number.isInteger(n)) {
      throw new TypeError(`${functionName} needs whole numbers for ${name}`);
    }
    if (n !== ((n as number) | 0)) {
      throw new RangeError(`${functionName} can't use ${name}`);
    }
  }
}

type Lists = Record<string, ArrayLike<number>>;

function doublesFrom(functionName: string, lists: Lists) {
  return Object.entries(lists).map(([name, list]) => {
    for (const n of Array.from(list)) needNumbers(functionName, { [name]: n });
    return Float64Array.from(list);
  });
}

function intsFrom(functionName: string, lists: Lists) {
  return Object.entries(lists).map(([name, list]) => {
    for (const n of Array.from(list)) needWhole(functionName, { [name]: n });
    return Int32Array.from(list);
  });
}

function needLength(
  functionName: string,
  length: number,
  lists: Record<string, ArrayLike<unknown>>,
) {
  for (const [name, list] of Object.entries(lists)) {
    if (list.length !== length) {
      throw new RangeError(`${functionName} needs ${length} numbers for ${name}`);
    }
  }
}

function accept(functionName: string, answer: number) {
  if (answer === REFUSED) {
    throw new RangeError(`${functionName} can't use one of these numbers`);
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

  /** Copies lists into free memory, growing it to fit, and says where each one starts. */
  function layOut(...lists: (Float64Array | Int32Array)[]): number[] {
    const starts: number[] = [];
    let end = free;
    for (const list of lists) {
      starts.push(end);
      end += 8 * Math.ceil(list.byteLength / 8);
    }
    const short = end - c.memory.buffer.byteLength;
    if (short > 0) {
      c.memory.grow(Math.ceil(short / 65536));
    }
    lists.forEach((list, i) => {
      new Uint8Array(c.memory.buffer, starts[i]).set(new Uint8Array(list.buffer));
    });
    return starts;
  }

  const doubles = (at: number, count: number) =>
    Array.from(new Float64Array(c.memory.buffer, at, count));
  const integers = (at: number, count: number) =>
    Array.from(new Int32Array(c.memory.buffer, at, count));

  return {
    tl_formula_tdee({ weight_kg, height_cm, age, activity, formula }) {
      needNumbers("tl_formula_tdee", { weight_kg, height_cm, age, activity });
      needWhole("tl_formula_tdee", { formula });
      const [tdee] = layOut(new Float64Array(1));
      const answer = c.tl_formula_tdee(
        weight_kg,
        height_cm,
        age,
        activity,
        formula,
        tdee,
      );
      accept("tl_formula_tdee", answer);
      return answer === NOT_ENOUGH ? null : doubles(tdee, 1)[0];
    },

    tl_follow({ weight_kg, kcal, guess, ...given }) {
      const settings = Object.fromEntries(
        SETTINGS.map((name, i) => [
          name,
          given[name] === undefined ? usual[i] : given[name],
        ]),
      );
      needNumbers("tl_follow", { guess, ...settings });
      const days = weight_kg.length;
      needLength("tl_follow", days, { kcal });
      const [weightsAt, kcalAt, settingsAt, offsetAt, countAt, foundAt] = layOut(
        ...doublesFrom("tl_follow", { weight_kg, kcal }),
        Float64Array.from(Object.values(settings)),
        new Int32Array(1),
        new Int32Array(1),
        new Float64Array(8 * days),
      );
      const answer = c.tl_follow(
        weightsAt,
        kcalAt,
        days,
        guess,
        settingsAt,
        offsetAt,
        countAt,
        foundAt,
      );
      accept("tl_follow", answer);
      // tl_day in C is 7 doubles, then set_aside, which is padded to 8 bytes.
      const count = integers(countAt, 1)[0];
      const each = Array.from({ length: count }, (_, n) => n);
      const fields = doubles(foundAt, 8 * count);
      const column = (field: number) => each.map((n) => fields[8 * n + field]);
      const aside = integers(foundAt, 16 * count);
      return {
        offset: integers(offsetAt, 1)[0],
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
      needWhole("tl_split", { kcal });
      needLength("tl_split", 7, { extra });
      const [extraAt, daysAt] = layOut(
        ...doublesFrom("tl_split", { extra }),
        new Int32Array(7),
      );
      accept("tl_split", c.tl_split(kcal, extraAt, daysAt));
      return integers(daysAt, 7);
    },

    tl_week_due({ today, has_tdee, phase, rate, calorie_floor, extra, saved }) {
      needNumbers("tl_week_due", { rate, calorie_floor });
      needWhole("tl_week_due", { today, phase });
      needLength("tl_week_due", 7, { extra });
      // tl_saved_week in C is 2 doubles, then 11 ints, padded to 8 bytes.
      const week = new Float64Array(8);
      if (saved) {
        const { start, since, kcal, days, phase, rate, floor } = saved;
        needNumbers("tl_week_due", { rate, floor });
        needWhole("tl_week_due", { start, since, kcal, phase });
        needLength("tl_week_due", 7, { days });
        week.set([rate, floor]);
        const ints = new Int32Array(week.buffer);
        ints.set(
          [start, since, kcal, phase, ...intsFrom("tl_week_due", { days })[0]],
          4,
        );
      }
      const [extraAt, savedAt, dueAt, startAt] = layOut(
        ...doublesFrom("tl_week_due", { extra }),
        week,
        new Int32Array(1),
        new Int32Array(1),
      );
      const answer = c.tl_week_due(
        today,
        Number(has_tdee),
        phase,
        rate,
        calorie_floor,
        extraAt,
        saved ? savedAt : 0,
        dueAt,
        startAt,
      );
      accept("tl_week_due", answer);
      return integers(dueAt, 1)[0] ? integers(startAt, 1)[0] : null;
    },

    tl_plan_week(given) {
      const { first_day, tdee, today, start, phase, rate, calorie_floor } = given;
      const { trend_kg, food_water_kg, kcal, extra } = given;
      const { given_start, given_kcal, given_phase, replaces } = given;
      needNumbers("tl_plan_week", { tdee, rate, calorie_floor });
      needWhole("tl_plan_week", { first_day, today, start, phase });
      needLength("tl_plan_week", kcal.length, { trend_kg, food_water_kg });
      needLength("tl_plan_week", 7, { extra });
      needLength("tl_plan_week", given_start.length, { given_kcal, given_phase });
      const [
        trendAt,
        waterAt,
        kcalAt,
        extraAt,
        startsAt,
        kcalsAt,
        phasesAt,
        oldAt,
        planAt,
      ] = layOut(
        ...doublesFrom("tl_plan_week", { trend_kg, food_water_kg, kcal, extra }),
        ...intsFrom("tl_plan_week", { given_start, given_kcal, given_phase, replaces }),
        new Int32Array(10),
      );
      const answer = c.tl_plan_week(
        first_day,
        trendAt,
        waterAt,
        kcalAt,
        kcal.length,
        tdee,
        today,
        start,
        phase,
        rate,
        calorie_floor,
        extraAt,
        startsAt,
        kcalsAt,
        phasesAt,
        given_start.length,
        oldAt,
        replaces.length,
        planAt,
      );
      accept("tl_plan_week", answer);
      const [target, limit, without, ...days] = integers(planAt, 10);
      return { target, limit: limit as Limit, without, days };
    },

    tl_weeks_cutting(given) {
      const { first_weigh_in, today } = given;
      const { break_first, break_last, given_start, given_phase } = given;
      needWhole("tl_weeks_cutting", { first_weigh_in, today });
      needLength("tl_weeks_cutting", break_first.length, { break_last });
      needLength("tl_weeks_cutting", given_start.length, { given_phase });
      const [firstsAt, lastsAt, startsAt, phasesAt, weeksAt] = layOut(
        ...intsFrom("tl_weeks_cutting", {
          break_first,
          break_last,
          given_start,
          given_phase,
        }),
        new Int32Array(1),
      );
      const answer = c.tl_weeks_cutting(
        first_weigh_in,
        firstsAt,
        lastsAt,
        break_first.length,
        startsAt,
        phasesAt,
        given_start.length,
        today,
        weeksAt,
      );
      accept("tl_weeks_cutting", answer);
      return integers(weeksAt, 1)[0];
    },

    tl_eats_more_unlogged(given) {
      const { first_day, start, since } = given;
      const { unlogged_kcal, kcal, given_start, given_since } = given;
      needWhole("tl_eats_more_unlogged", { first_day, start, since });
      needLength("tl_eats_more_unlogged", kcal.length, { unlogged_kcal });
      needLength("tl_eats_more_unlogged", given_start.length, { given_since });
      const [unloggedAt, kcalAt, startsAt, sincesAt, mentionAt] = layOut(
        ...doublesFrom("tl_eats_more_unlogged", { unlogged_kcal, kcal }),
        ...intsFrom("tl_eats_more_unlogged", { given_start, given_since }),
        new Int32Array(1),
      );
      const answer = c.tl_eats_more_unlogged(
        first_day,
        unloggedAt,
        kcalAt,
        kcal.length,
        startsAt,
        sincesAt,
        given_start.length,
        start,
        since,
        mentionAt,
      );
      accept("tl_eats_more_unlogged", answer);
      return integers(mentionAt, 1)[0] === 1;
    },
  };
}
