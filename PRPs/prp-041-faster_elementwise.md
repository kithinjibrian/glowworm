## FEATURE: Faster element-by-element operations: one loop into a pre-made list, with the overflow check inside it

## OBJECTIVE

The operations that combine arrays value by value run four to nine times faster, with the same results and errors. These are `+`, `-`, `*`, `/`, the comparisons, `where`, `maximum` and the rest. Measured on a million `f64`s, `a + b` takes about 48 ms and `a * b + 1` on integers about 106 ms, where a plain Lugha loop takes 5 ms and NumPy about 1. That cost shows up in every numeric program, and most in training a network, where most of a step outside `matmul` is this kind of work.

Nothing a caller writes changes. This is speed only.

## CONTEXT

- Read first: `src/elementwise.la` (`map`, `zip_with`), `src/arith.la` (`add` … `abs`, `all_fit`), `src/compare.la` (`where`, `maximum`), `src/broadcast.la` (`broadcast_positions`).
- Changes `src/elementwise.la`, `src/arith.la`, `src/compare.la`, `docs/design.md`, `CHANGELOG.md` and `TODO.md`; adds `examples/speed.la` and `test/elementwise_speed_test.la`.
- The design rules this keeps:
  - **Integer arithmetic is checked**: an overflow is `Overflow`, naming the first index in row-major order.
  - **Broadcasting, as the array API defines it.**
  - **Views read their values through their strides**, as `values()` gathers them.
- Open questions it depends on: none.

### What the measurements showed

On a million values, built with `-O2`:

| What | ms |
| --- | --- |
| A plain Lugha loop writing `x + y` into a pre-made list | 5 |
| Lugha's `xs.map(f)`; `gw.map`, `gw.exp` | 10 |
| `zip_with`'s `iter().zip().map().collect()` | 25–29 |
| An `Option` per value (17), then unwrapped one by one into a growing list (10) | 27 |
| `gw.add`, same shape | 37 |
| `a + b`, `a + 0.5` | 47–49 |
| `less`, `maximum`, `divide` | 22–35 |
| `where` | 42 |
| integer `ints * ints + 1` (two checked operations) | 106 |
| `sum`, `max_axis` | 1–6 (already fast) |

**A prototype of one loop** fixes it: the check inside the loop, writing into a list made at full length first. It took 5 ms for `f64` `x + y`, 5 ms for checked `i64`, and 7 ms with the operation passed as a closure, as `zip_with` passes it. The iterator chain and the separate check pass cost the rest.

## REQUIREMENTS

### Must Do

- **`zip_with`** makes its result in one loop over a list made at full length, with three cases:
  - **The same shape:** position by position.
  - **One side 0-D:** that side's one value is used throughout, with no positions worked out.
  - **Any other broadcast:** through the positions it uses today.
  - The list is made from the first value `f` gives. Since `zip_with` has no bound to make a value from, an empty result returns at once.
- **A package function `zip_checked(a, b, f)`**, for `f` giving an `Option`, does the same loop and returns `Overflow` with the index of the first `None` in row-major order. It replaces `all_fit(zip_with(…))` in `add`, `subtract` and `multiply`.
- **`map_checked(a, f)`** does the same for one array, replacing `all_fit(map(…))` in `negative` and `abs`.
- **`where`** fills its result in one loop, with a fast path when all three shapes are equal.
- **Results, errors and their indexes are exactly as before**, including `-0.0`, NaN, the first overflow in row-major order when broadcasting, empty arrays, 0-D arrays and views.
- **`examples/speed.la`** times the operations in the table on a million values, the best of five rounds, so later work can measure against it: `lughac run -O2 examples/speed.la`. (Found while building: one round per operation varied two- to threefold on a busy machine, so it keeps the best of five.)
- **Targets**, each on a million values with `-O2`, checked by that example and reported, not asserted by tests, since timings vary by machine:
  - `a + b`, `a + 0.5`, `less`, `maximum`, `divide`: 12 ms or less;
  - `where`: 15 ms or less;
  - integer `ints * ints + 1`: 25 ms or less.
- Update the design and the changelog, and `TODO.md` with the plan agreed after this: `std` and `var`; `tanh`, `sinh`, `cosh`, `expm1` and `log1p`; `f32` arrays when a need comes.

### Must NOT Do

- **No change to any public signature or result.**
- **No change to reductions** (`sum` and kin, already 1 to 15 ms), `matmul`, `floor_divide` or `remainder`. The last two gain from `zip_with` anyway, and their checks stay as they are.
- **No unchecked fast path for integers**: the check stays, inside the loop.
- **No strided reading in place of `values()`**: reading a view still gathers it once (15 ms for a transposed million), which is a piece of its own if a need shows.

## DESIGN

`src/elementwise.la` gets the loops. A private helper fills the result for given read positions. The three cases differ only in how they read: the flat position itself for the same shape, a fixed value for a 0-D side, and `broadcast_positions` otherwise. `zip_checked` and `map_checked` are package functions next to `zip_with` and `map`. Each walks the values with the check inside and stops at the first `None`, turning its flat position into an index with `arith.la`'s `index_of`, which moves to `elementwise.la` with them. `all_fit` stays for `linalg.la`, whose results are already a list of `Option`s.

## CALLS MADE IN DISCOVERY

- **Measure first, then fix the measured cost.** The table shows the iterator chain and the check pass cost about 40 of the 48 ms, so the fix is the loop. Broadcasting's positions, the views and the closures were each measured and cost little here.
- **Keep the closure (`f`)**: going through it costs 7 ms against 5 for a hand-written loop. Writing a loop per operation would multiply code for 2 ms.
- **Make the list from the first value**, since `zip_with` is generic with no way to make a `V`, and growing a list by `push` was a measured cost.
- **Timing targets in an example, not tests**: a timing test would fail on a slow or busy machine. `examples/speed.la` keeps the numbers reproducible, which no scratch file would.
- **Strided reading left out**: gathering a view once costs 15 ms per million, small next to the 40 saved here, and touches every module.

## TESTS

In `test/elementwise_speed_test.la`, the behaviour each new path must keep (the existing tests of every operation must pass unchanged):

- [ ] `zip_with` and `+` for the same shape, a 0-D on either side, a row, a column, and both broadcast (`[3, 1]` with `[1, 4]`), each equal to the value worked out by hand.
- [ ] Empty results: `[0, 3]` with `[3]`, and `[0]` with a 0-D; 0-D with 0-D.
- [ ] Views on each path: a transposed and a reversed array, with the same shape, a 0-D and a row.
- [ ] Overflow at two places reports the first in row-major order, with the same shape, with a 0-D, and broadcast; `negative` and `abs` of `i64.MIN` at the second of three places.
- [ ] `where` with the same shapes, with a 0-D condition, and broadcast, with views.
- [ ] Floats: NaN, infinities and `-0.0` through `+`, `maximum` and `where`, unchanged.

## ACCEPTANCE

- [ ] Every existing test passes unchanged, and the new ones pass
- [ ] `examples/speed.la` meets the targets on this machine; the numbers before and after are reported
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] CHANGELOG, design and TODO updated
