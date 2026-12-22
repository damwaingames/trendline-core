# trendline-core

The calculations behind [trendline](https://github.com/damwaingames/trendline-tui): trend weight, TDEE (the calories you burn in a day) and weekly calorie and macro targets. They're in C, so that apps in different languages give the same answers. It works from Python 3.15 or later, and from JavaScript through WebAssembly.

## Install it

```sh
pip install trendline-core
npm install trendline-core
```

There are Python wheels for Linux and macOS on x86-64 and ARM, and for Windows on x86-64. Anywhere else, installing it needs a C compiler.

## Use it

Functions and constants have the same names in every language. [`c/trendline_core.h`](https://github.com/damwaingames/trendline-core/blob/main/c/trendline_core.h) says what each one takes. NaN is anything that's missing.

| | Python | JavaScript | C |
| --- | --- | --- | --- |
| There isn't enough to go on | `None` | `null` | `TL_NOT_ENOUGH` |
| Bad input, such as a weight of 0 | `ValueError` | `RangeError` | `TL_REFUSED` |
| Something that isn't a number, such as `null`, or a day or code that isn't whole | `TypeError` | `TypeError` | |

### Python

```python
from trendline_core import TL_FORMULA_MIDWAY, tl_follow, tl_formula_tdee

tl_formula_tdee(
    weight_kg=70, height_cm=170, age=40, activity=1.5, formula=TL_FORMULA_MIDWAY
)  # 2226.75

nan = float("nan")
days = tl_follow(weight_kg=[80, nan, 79.6], kcal=[2100, 2000, nan], guess=2226.75)
days["trend_kg"][-1], days["tdee"][-1]  # 79.78 kg and 2247.57 kcal, to 2 decimals
```

### JavaScript

Compile `trendline_core.wasm` however suits your app, then pass it to `load`. This is for a browser, with Vite:

```ts
import { load, TL_FORMULA_MIDWAY } from "trendline-core";
import url from "trendline-core/trendline_core.wasm?url";

const core = await load(await WebAssembly.compileStreaming(fetch(url)));

core.tl_formula_tdee({
  weight_kg: 70,
  height_cm: 170,
  age: 40,
  activity: 1.5,
  formula: TL_FORMULA_MIDWAY,
}); // 2226.75

const days = core.tl_follow({
  weight_kg: [80, NaN, 79.6],
  kcal: [2100, 2000, NaN],
  guess: 2226.75,
});
days.trend_kg.at(-1); // 79.78, to 2 decimals
```

## Test cases

[`tests/cases.txt`](https://github.com/damwaingames/trendline-core/blob/main/tests/cases.txt) has made-up inputs for all ten functions, with trendline's answers. Python and JavaScript both have to match them, including which inputs are refused.

The file is an unchanged copy from trendline-tui at commit [`9d468f2`](https://github.com/damwaingames/trendline-tui/blob/9d468f2bbb612d319ed9dac835689a6759ca3529/tests/cases.txt). Don't edit it here. If it changes there, copy it again and update the commit.

## Work on the code

You need [uv](https://docs.astral.sh/uv/getting-started/installation/), [pnpm](https://pnpm.io/installation), Node 26 and a C compiler.

```sh
git clone https://github.com/damwaingames/trendline-core
cd trendline-core
uv sync
pnpm install
uv run prek install
uv run pytest
```

To build and test the WebAssembly version, unpack [wasi-sdk 35](https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-35) and say where it is:

```sh
export WASI_SDK_PATH=~/wasi-sdk-35.0-x86_64-linux
pnpm build
pnpm test
```

Two scripts look for memory errors and undefined behaviour in the C. They need Linux, with GCC for the first and Clang for the second:

```sh
tests/run_sanitized.sh
fuzz/run.sh
```

GitHub Actions runs all of this on every push, builds a wheel for each platform and tests all but the Apple silicon one. The Apple silicon workflow tests that, and has to be started by hand.

## Licence

[AGPL-3.0](https://github.com/damwaingames/trendline-core/blob/main/LICENSE)
