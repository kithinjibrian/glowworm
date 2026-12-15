## FEATURE: Take the larger or smaller of two arrays value by value, and clip an array between bounds

## OBJECTIVE

A caller takes, value by value and broadcasting, the larger or the smaller of two number arrays, and holds an array's values between a lower and an upper bound. NaN is never lost: a NaN on either side gives NaN.

```lugha
let a = gw.from([4], [1, 5, 3, 7])?;
let b = gw.from([4], [4, 5, 6, 2])?;
gw.maximum(a, b)?                    // array([4, 5, 6, 7])
gw.minimum(a, b)?                    // array([1, 5, 3, 2])
gw.maximum(a, gw.full([], 4)?)?      // broadcasting: array([4, 5, 4, 7])

let nan = 0.0 / 0.0;
gw.maximum(gw.from([3], [nan, 1.0, 1.0])?, gw.from([3], [1.0, nan, 2.0])?)?
                                     // array([NaN, NaN, 2.0])

let x = gw.from([4], [-2, 0, 5, 9])?;
gw.clip(x, gw.full([], 0)?, gw.full([], 6)?)?   // array([0, 0, 5, 6])
gw.clip(x, gw.full([], 6)?, gw.full([], 2)?)?   // array([2, 2, 2, 2]): bounds crossed, the upper wins
gw.clip(x, gw.zeros<i64>([3])?, gw.full([], 6)?)    // Err(ShapeMismatch([4], [3]))
```

## CONTEXT

- Read first: `src/compare.la`, `src/elementwise.la`, and the design's sections "Element types", "Arithmetic" and "Names".
- Changes `src/compare.la`, `src/lib.la` and `test/compare_test.la`.
- The design rules this builds:
  - **Names follow the array API standard**: `maximum`, `minimum`, `clip`.
  - **Arrays of different shapes are combined by broadcasting**, with shapes that can't be broadcast an error naming both.
  - **Floats aren't checked**: NaN follows the standard's special cases.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- In `src/compare.la`, each `public`, documented and broadcasting, returning `Result<NdArray<T>, ArrayError>`, for `T: Num`:
  - `maximum(a, b)`: at each index, the larger of the two values.
  - `minimum(a, b)`: the smaller.
  - `clip(x, low, high)`: each value of `x` raised to `low` and then lowered to `high`, so the result is `minimum(maximum(x, low), high)`, and its shape is the three shapes broadcast together.
- NaN, as the array API says: a NaN in either input of `maximum` or `minimum`, or in any of `x`, `low` and `high` for `clip`, gives NaN at that index.
- When two values are equal, `maximum` and `minimum` give the second, as NumPy does; so `maximum(-0.0, 0.0)` is `0.0` and `maximum(0.0, -0.0)` is `-0.0`.
- Where `low` is above `high`, `clip` gives `high`, as NumPy does.
- Shapes that can't be broadcast are `ShapeMismatch`.
- Export the three functions; add them to the changelog.

### Must NOT Do

- No `None` bound for `clip`: Lugha has no default arguments, and a one-sided clip is `maximum` or `minimum`.
- No single-value forms (`clip(x, 0, 6)` with plain numbers): bounds are 0-D arrays, as for every other two-array function.
- No reductions (`max` and `min` over an axis): they come with reductions.

## DESIGN

`maximum` is `zip_with` with a function that returns `x` when `x` is NaN, then `y` when `y` is NaN, then `x` when `x > y`, else `y`. A value is NaN exactly when it doesn't equal itself, which `Num`'s `!=` gives with no float bound; for integers that test is never true. `minimum` is the same with `<`. Lugha's own `<` and `>` are false with NaN, so without the first two tests a NaN would be lost whenever it was the first value.

`clip` is `minimum(maximum(x, low)?, high)`: the two steps broadcast in turn, which gives the same shape as broadcasting all three, carries NaN from any of the three, and lets `high` win when the bounds cross.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5 and the array API standard (2025.12, where these arrived in 2023.12 and `clip`'s NaN cases in 2024.12):

- **NaN propagates**, as the standard requires and NumPy does.
- **Equal values give the second.** The standard leaves the order of signed zeros to the library; NumPy gives the second, and the plain `x > y` test gives that too.
- **Crossed bounds give `high`.** The standard leaves this unspecified; NumPy gives `high`, and `minimum(maximum(x, low), high)` gives it with no extra check. Refusing it was weighed: it would need a pass over every pair of bounds and a new error, for a case NumPy accepts.
- **`clip`'s result shape is all three broadcast together**, as NumPy gives (`clip` of `[3]` with a `[2, 3]` lower bound is `[2, 3]`). The standard asks only that the three be compatible.
- **Bounds are arrays, never absent**: see Must NOT Do.
- **They live in `compare.la`**: they choose between values by comparing them, like `where`. It grows to about 170 lines.

## TESTS

In `test/compare_test.la`:

- [ ] `maximum` and `minimum` of two `[4]` `i64` arrays, and of two `f64` arrays.
- [ ] Both broadcast a 0-D array against a `[4]` one, and a `[2, 1]` column against a `[3]` row.
- [ ] NaN on either side gives NaN; a NaN against a NaN gives NaN.
- [ ] Equal values give the second: `maximum` and `minimum` of `-0.0` and `0.0`, both ways round.
- [ ] `clip` with 0-D bounds, with array bounds, and with all three broadcast (`[3]` `x`, `[2, 3]` lower, 0-D upper, giving `[2, 3]`).
- [ ] `clip` with crossed bounds gives the upper bound.
- [ ] `clip` with NaN in `x`, in `low` and in `high` gives NaN there.
- [ ] Each refuses shapes that don't broadcast.
- [ ] Empty and 0-D arrays keep their shapes.

## ACCEPTANCE

- [ ] The three functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
