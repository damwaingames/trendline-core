# trendline-core

The calculations behind [trendline](https://github.com/damwaingames/trendline-tui): trend weight, TDEE (the calories you burn in a day) and weekly calorie and macro targets. They're in C, so that apps in different languages give the same answers. It works from Python 3.15 or later, and from JavaScript through WebAssembly.

There's no release yet. Only `tl_formula_tdee` is written so far, out of ten functions.

## Use it

Functions and constants have the same names in every language. [`c/trendline_core.h`](c/trendline_core.h) says what each one takes. NaN is anything that's missing.

| | Python | JavaScript | C |
| --- | --- | --- | --- |
| There isn't enough to go on | `None` | `null` | `TL_NOT_ENOUGH` |
| Bad input, such as a weight of 0 | `ValueError` | `RangeError` | `TL_REFUSED` |

### Python

```python
from trendline_core import TL_FORMULA_MIDWAY, tl_formula_tdee

tl_formula_tdee(
    weight_kg=70, height_cm=170, age=40, activity=1.5, formula=TL_FORMULA_MIDWAY
)  # 2226.75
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
```

## Test cases

[`tests/cases.txt`](tests/cases.txt) has made-up inputs for all ten functions, with trendline's answers. Python and JavaScript both have to match them, including which inputs are refused. Each test run lists the functions that aren't written yet.

The file is an unchanged copy from trendline-tui at commit [`b632f79`](https://github.com/damwaingames/trendline-tui/blob/b632f79b579c95d5203dacbc27af8bfc0dfb385a/tests/cases.txt). Don't edit it here. If it changes there, copy it again and update the commit.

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

GitHub Actions runs all of this on every push, and builds and tests a wheel on each platform.

## Licence

[AGPL-3.0](LICENSE)
