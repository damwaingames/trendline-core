const REFUSED = -1;
const NOT_ENOUGH = 0;

export const TL_FORMULA_NOT_CHOSEN = 0;
export const TL_FORMULA_HIGHER = 1;
export const TL_FORMULA_MIDWAY = 2;
export const TL_FORMULA_LOWER = 3;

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

export interface TrendlineCore {
  /** null if there isn't enough to go on. Throws a RangeError for bad input. */
  tl_formula_tdee(given: FormulaInputs): number | null;
}

interface CompiledC {
  memory: WebAssembly.Memory;
  __heap_base: WebAssembly.Global<"i32">;
  tl_formula_tdee(
    weight_kg: number,
    height_cm: number,
    age: number,
    activity: number,
    formula: number,
    tdee: number,
  ): number;
}

/** Takes the package's trendline_core.wasm, compiled. */
export async function load(wasm: WebAssembly.Module): Promise<TrendlineCore> {
  const { exports } = await WebAssembly.instantiate(wasm);
  const c = exports as unknown as CompiledC;
  // C never allocates, so everything from here on is free for its outputs.
  const outputs = c.__heap_base.value;

  return {
    tl_formula_tdee({ weight_kg, height_cm, age, activity, formula }) {
      const found = c.tl_formula_tdee(
        weight_kg,
        height_cm,
        age,
        activity,
        formula,
        outputs,
      );
      if (found === REFUSED) {
        throw new RangeError("tl_formula_tdee can't use one of these numbers");
      }
      if (found === NOT_ENOUGH) {
        return null;
      }
      return new DataView(c.memory.buffer).getFloat64(outputs, true);
    },
  };
}
