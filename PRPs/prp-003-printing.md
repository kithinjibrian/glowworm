## FEATURE: Print an array as NumPy does: nested by axis, aligned, and shortened when large

## OBJECTIVE

An array prints so its shape can be seen, in the form NumPy users already read. Each output below is NumPy 2.5.5's, with glowworm's differences (shape written `[…]`, no `dtype`) applied.

```text
from([2, 3], [1, 2, 3, 4, 5, 6])
array([[1, 2, 3],
       [4, 5, 6]])

from([2, 3], [1, -20, 3, 400, 5, 6])
array([[  1, -20,   3],
       [400,   5,   6]])

from([2, 2, 2], [0, 1, 2, 3, 4, 5, 6, 7])
array([[[0, 1],
        [2, 3]],

       [[4, 5],
        [6, 7]]])

from([], [7])            array(7)
from([0], [])            array([])
from([0, 4], [])         array([], shape=[0, 4])

2000 values, shape [2000]
array([   0,    1,    2, ..., 1997, 1998, 1999], shape=[2000])

1100 values, shape [110, 10]
array([[   0,    1,    2, ...,    7,    8,    9],
       [  10,   11,   12, ...,   17,   18,   19],
       [  20,   21,   22, ...,   27,   28,   29],
       ...,
       [1070, 1071, 1072, ..., 1077, 1078, 1079],
       [1080, 1081, 1082, ..., 1087, 1088, 1089],
       [1090, 1091, 1092, ..., 1097, 1098, 1099]], shape=[110, 10])
```

## CONTEXT

- Read first: `src/array.la`, `test/print_test.la`, and the design's section "Printing".
- Adds `src/format.la`; changes `src/array.la` (the `Display` impl calls into `format.la`) and `test/print_test.la`.
- The design rules this builds:
  - **Values nested by axis inside `array(…)`, aligned to a common width.**
  - **A 0-D array prints its one value**, `array(7)`.
  - **More than 1000 values are shortened** to the first and last three along each axis, with `...` between and the shape shown after.
  - **Operations touch nothing outside themselves**: printing builds a string and keeps no settings.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **Nesting:** one `[` … `]` per axis. Values on the last axis are separated by `, `. Between sub-arrays of an outer axis comes `,`, a line break, one blank line for every axis below the last two, then spaces up to the column after `array(` and the brackets already open.
- **Alignment:** every value is right-aligned, padded with spaces to the width of the widest value printed (counted in characters, as `"{x}"` prints it). Values hidden by shortening don't count.
- **0-D:** `array(v)`.
- **No values:** `array([])` when the array has one axis; `array([], shape=[…])` when it has more.
- **Shortening:** when the array holds more than 1000 values, every axis longer than 6 shows its first 3 and last 3 entries with `...` between: as an item (`..., `) on the last axis, and as a line of its own (`...,`, followed by the same separator as other rows) on an outer axis. `, shape=[…]` then comes before the closing `)`.
- Move the formatting into `src/format.la`, package-visible, so `array.la` stays about the array and its checks.
- Update the changelog.

### Must NOT Do

- **Don't wrap long lines.** NumPy breaks a row longer than 75 characters onto more lines. That is the next printing PRP, so this one stays small; until then a long row prints on one line.
- **Don't format floats as NumPy does** (`1.   ,  2.5  `, decimal points aligned). Values print as their own `Display` gives them (`1.0`, `2.5`), right-aligned. Matching NumPy needs float formatting Lugha's reference doesn't cover; it is in TODO.
- **Don't add print options** (threshold, edge items, precision). NumPy's are global settings, which rule 3 rules out; a function taking options can come when a use asks for it.

## DESIGN

`Display` for `NdArray<T: Display>` calls a package function in `format.la`, passing the shape and the values. `format.la` works in two passes:

1. **Choose what shows.** For each axis, the positions printed: all of them, or when shortening and the axis is longer than 6, `0, 1, 2, gap, d-3, d-2, d-1`. Render every shown value with `"{x}"` and take the widest, by `char_count()`.
2. **Write it.** Recurse over the axes from the first, keeping the depth for indentation. The last axis writes its padded values joined by `, `; an outer axis writes its sub-arrays joined by the separator; a gap writes `...`.

A value's position in the flat list is worked out from its index in row-major order, the same rule `from` relies on.

## CALLS MADE IN DISCOVERY

- **Follow NumPy's text exactly where glowworm has the same thing**, checked against NumPy 2.5.5 run in a scratch environment: the indentation, blank lines between 3-D blocks, `...,` rows, and width taken over shown values only. Alternative: Rust ndarray's format, which few readers know.
- **Shape written `[2000]`, not `(2000,)`**: glowworm writes shapes as `i64[]` everywhere else, in `shape()` and in its errors. Alternative: copy Python's tuple.
- **No `dtype=`**: the element type is in the array's static type, so printing it adds nothing. NumPy shows it on empty arrays only because it can't be seen from the values.
- **Line wrapping waits for its own PRP**, and float formatting for later, so this one is buildable and testable in a sitting. Alternative: all at once.
- **Threshold 1000 and 3 edge items, fixed**: NumPy's defaults, so outputs match what users have seen.
- **Two of today's tests change**, since the old output is what this PRP replaces: the `[2, 3]` array now prints nested, and the 0-D array prints `array(7)` instead of `array([7])`, as the design decided.

## TESTS

In `test/print_test.la`, each expected text as in the objective:

- [ ] 1-D: `array([1, 2, 3, 4, 5, 6])`
- [ ] 2-D, `[2, 3]`
- [ ] Mixed widths and a negative value, right-aligned
- [ ] 3-D, with the blank line between blocks
- [ ] 4-D, with two blank lines between the outermost blocks
- [ ] Length-1 axes, `[1, 3, 1]`: `array([[[0],\n        [1],\n        [2]]])`
- [ ] 0-D: `array(7)`
- [ ] Empty: `[0]` gives `array([])`; `[0, 4]` and `[2, 0]` give `array([], shape=[…])`
- [ ] Exactly 1000 values: not shortened (a `[1000]` array whose printed form contains no `...`)
- [ ] 1001 values: shortened, `array([   0,    1,    2, ...,  998,  999, 1000], shape=[1001])`
- [ ] 2-D shortened, `[110, 10]`, as in the objective
- [ ] 3-D shortened, `[12, 10, 10]`: a `...,` line between blocks with blank lines around it
- [ ] An axis of 6 or fewer inside a shortened array is printed whole

## ACCEPTANCE

- [ ] Every case above prints exactly as stated
- [ ] `lughac run examples/main.la` prints its `[2, 3]` array nested, as in the objective's first case
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
