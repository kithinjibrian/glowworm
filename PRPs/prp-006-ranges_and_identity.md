## FEATURE: Make ranges and identity-like arrays: `arange`, `linspace` and `eye`

## OBJECTIVE

A caller makes a 1-D array of evenly spaced numbers, by step for integers or by count for floats, and a 2-D array of ones on a diagonal.

```lugha
gw.arange(0, 5, 1)?           // array([0, 1, 2, 3, 4])
gw.arange(0, 10, 3)?          // array([0, 3, 6, 9])
gw.arange(5, 0, -2)?          // array([5, 3, 1])
gw.arange(5, 5, 1)?           // array([]): stop is never reached
gw.arange(0, 5, -1)?          // array([]): the step walks away from stop
gw.arange(0, 5, 0)            // Err(ZeroStep(0, 5))

gw.linspace(0.0, 1.0, 5)?     // array([0.0, 0.25, 0.5, 0.75, 1.0])
gw.linspace(1.0, 0.0, 3)?     // array([1.0, 0.5, 0.0])
gw.linspace(2.0, 3.0, 1)?     // array([2.0])
gw.linspace(0.0, 1.0, 0)?     // array([])
gw.linspace(0.0, 1.0, -1)     // Err(NegativeDimension([-1]))

gw.eye<i64>(3, 3, 0)?         // array([[1, 0, 0],
                              //        [0, 1, 0],
                              //        [0, 0, 1]])
gw.eye<i64>(2, 3, 1)?         // array([[0, 1, 0],
                              //        [0, 0, 1]])
gw.eye<f64>(2, 2, -1)?        // array([[0.0, 0.0],
                              //        [1.0, 0.0]])
```

## CONTEXT

- Read first: `src/create.la`, `src/array.la`, `src/error.la`, `test/create_test.la`, and the design's sections "Making an array", "Element types" and "Names".
- Changes `src/create.la`, `src/error.la`, `src/lib.la`, `test/create_test.la` and `test/error_test.la`.
- The design rules this builds:
  - **Every way to make an array runs the same shape checks**, through `check_shape`.
  - **A bad input is a value, not a crash**: a step of 0 and a range too long to count are errors.
  - **Names and parameter order follow the array API standard**: `arange(start, stop, step)`, `linspace(start, stop, num)`, `eye(n_rows, n_cols, k)`.
  - **`Scalar` gives a zero and a one**, which is all `eye` needs.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `public fun arange(start: i64, stop: i64, step: i64): Result<NdArray<i64>, ArrayError>`: the values `start, start + step, …` that are before `stop` when `step` is positive, or after it when negative; `stop` itself never included. Its length is `ceil((stop - start) / step)`, or 0 when that is below 1.
- `public fun linspace(start: f64, stop: f64, num: i64): Result<NdArray<f64>, ArrayError>`: `num` values from `start` to `stop`, both included. The value at `i` is `start + i · step`, with `step = (stop - start) / (num - 1)`, except that the last is `stop` exactly, as in NumPy. `num` 1 gives `[start]`; 0 gives an empty array.
- `public fun eye<T: Scalar>(n_rows: i64, n_cols: i64, k: i64): Result<NdArray<T>, ArrayError>`: shape `[n_rows, n_cols]`, one at every `[i, j]` with `j - i == k`, zero elsewhere. A `k` that misses every position gives all zeros.
- Errors:
  - `arange` with `step` 0: new variant `ZeroStep(i64, i64)`, holding start and stop: `"a range from 0 to 5 can't have a step of 0"`.
  - `arange` whose length can't be counted in an `i64`: new variant `RangeTooLong(i64, i64, i64)`, holding start, stop and step: `"a range from -9223372036854775808 to 9223372036854775807 by 1 has too many values to count"`.
  - `linspace` with a negative `num`, and `eye` with a negative or too large shape, return what `check_shape` returns for `[num]` and `[n_rows, n_cols]`.
- Export the three functions from `src/lib.la`; doc comments on them and the new variants; add them to the changelog.

### Must NOT Do

- Don't make `arange` generic or give it floats. A float step gives a length that depends on rounding, which NumPy itself warns against; `linspace` is the float form. It can be widened when arithmetic gives `Scalar` its operations.
- Don't add `linspace`'s `endpoint` choice or `eye`'s square-only short form: Lugha has no default arguments, so each would be another function. Add them when a use asks.
- Don't check `linspace`'s inputs for NaN or infinity: floats aren't checked, as the design says.

## DESIGN

**`arange`'s length can't overflow.** `stop - start` overflows `i64` when the two are far apart (`i64.MIN` to `i64.MAX`). The distance is taken in `u64` instead, where it always fits: both ends are reinterpreted with `truncate<u64>()` and subtracted with `wrapping_sub`, which is exact because the larger minus the smaller is below 2⁶⁴. The length `(distance − 1) / |step| + 1` then fits `u64`, and `try_into<i64>()` refuses it when it doesn't fit `i64`. Every value `start + i · step` lies between `start` and `stop`, so building them can't overflow either. This was checked by compiling: `i64.MIN` to `i64.MAX` by 1 is refused, by 2⁶² gives 4 values, and `i64.MAX` down to `i64.MIN` by `i64.MIN` gives 2.

**`linspace`** turns `i` into an `f64` with `i.round<f64>()`, exact for every count an array can hold; Lugha has no lossy `as` from `i64` to `f64`.

**`eye`** fills `zeros` and sets the diagonal in one pass over the rows: row `i` holds its one at column `i + k` when that is inside `0..n_cols`.

All three go in `create.la`, beside the other creators; it stays well under 500 lines.

## CALLS MADE IN DISCOVERY

- **Always every parameter, in the array API's order.** Lugha has neither default nor named arguments, so `arange(stop)`, `linspace(…, endpoint)` and `eye(n)` can't be the same function. Short forms come as named functions when a use asks. Alternative: several functions now.
- **`arange` is for `i64` only.** Alternative: generic over `Scalar`, which would need arithmetic `Scalar` doesn't have yet, and a float length rule NumPy advises against.
- **`linspace` is for `f64` only**, for the same reason; it gives what `arange` can't.
- **`linspace`'s negative count is `NegativeDimension([num])`**: the count is the array's one dimension, so the error is the one `from` gives for that shape. Alternative: a new variant for it.
- **The last value of `linspace` is `stop` exactly**, as NumPy makes it, so rounding in `start + (num − 1) · step` never leaves the end slightly off.
- **Two new variants, `ZeroStep` and `RangeTooLong`**, named for what was wrong. `RangeTooLong` only happens across most of the `i64` range with a step of 1; a range that can be counted but not allocated still crashes, the known limit.

## TESTS

In `test/create_test.la`:

- [ ] `arange` counting up, by 1 and by 3, where the last step falls short of `stop`.
- [ ] `arange` counting down with a negative step.
- [ ] `arange` empty when `start == stop`, and when the step walks away from `stop`.
- [ ] `arange` with step 0 is `ZeroStep(0, 5)`.
- [ ] `arange(i64.MIN, i64.MAX, 1)` is `RangeTooLong`; `arange(i64.MIN, i64.MAX, 2^62)` gives 4 values; `arange(i64.MAX, i64.MIN, i64.MIN)` gives 2.
- [ ] `linspace(0.0, 1.0, 5)`, a descending one, `num` 1, `num` 0, and a negative `num` as `NegativeDimension([-1])`.
- [ ] `linspace`'s last value equals `stop` exactly in a case where `start + (num − 1) · step` rounds away from it: `linspace(0.0, 0.9, 4)`, whose last value is `0.9`, not `0.8999999999999999` (found by searching small cases).
- [ ] `eye` square with `k` 0, wide with `k` 1, below the diagonal with `k` -1, and with a `k` past the last column giving all zeros.
- [ ] `eye` with a negative size is `NegativeDimension([-1, 2])`.

In `test/error_test.la`:

- [ ] `ZeroStep` and `RangeTooLong` print their messages.

## ACCEPTANCE

- [ ] `arange`, `linspace` and `eye` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
