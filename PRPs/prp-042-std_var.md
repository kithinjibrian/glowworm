## FEATURE: Standard deviation and variance: `std` and `var`, over the whole array, one axis or several

## OBJECTIVE

A caller measures how spread out an array's values are, over all of them or along axes, as the array API's `std` and `var` do. `correction` is written out: 0 for the population's spread (NumPy's default) and 1 for a sample's. The results are NumPy's to the bit where NumPy's adding order is glowworm's, as `sum` and `mean` already are.

```lugha
let x = gw.from([8], [2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0])?;
gw.var(x, 0.0)?                          // 4.0
gw.std(x, 0.0)?                          // 2.0
gw.var(x, 1.0)?                          // 4.571428571428571, the sample variance

let m = gw.from([2, 3], [1.0, 2.0, 3.0, 4.0, 6.0, 11.0])?;
gw.var_axis(m, 0, 0.0, false)?           // array([ 2.25,  4.  , 16.  ])
gw.std_axis(m, -1, 0.0, false)?          // array([0.81649658, 2.94392029])
gw.var_axes(m, [0, 1], 0.0, false)?      // array(10.91666667)

gw.var(gw.from([1], [1.0])?, 1.0)        // Err(BadCorrection(…)): one value leaves nothing to divide by
```

## CONTEXT

- Read first: `src/reduce.la` (`mean`, `sum`, `non_empty`), `src/reduce_axis.la` (`mean_axes`, `lanes`, `each_checked`), `src/scalar.la` (`Float`, `add_up`), `src/error.la`, and the design's section on reductions.
- Changes `src/error.la`, `src/lib.la`, `docs/design.md`, `CHANGELOG.md` and `TODO.md`; adds `src/statistics.la` and `test/statistics_test.la`.
- The design rules this builds:
  - **A whole-array reduction gives a plain value**; along axes the name gains `_axis` or `_axes`, with `keep`.
  - **Floats are summed in pairs, as NumPy does**, so `sum` and `mean` are NumPy's to the bit.
  - **An empty array, or an axis of length 0, is `EmptyArray` for `mean`**, not NumPy's NaN with a warning.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **`var(a, correction)`** gives the sum of the squared differences from the mean, divided by `N − correction`, where `N` is the number of values. **`std(a, correction)`** is its square root. Both are for floats only, as `mean` is, and give a plain value.
- **`var_axis(a, axis, correction, keep)` and `std_axis`** do the same along one axis. **`var_axes(a, axes, correction, keep)` and `std_axes`** do it over several, with lanes read as `mean_axes` reads them.
- **The steps are NumPy's**, in this order:
  1. The mean, a sum added in pairs over `N`.
  2. Each value's difference from it.
  3. Each difference squared.
  4. Their sum, added in pairs.
  5. That sum divided by `N − correction`.
  6. For `std`, the square root of the result.
- **`correction` is a float**, as the array API and NumPy's `ddof` allow, so `1.5` works.
- **NaN and infinity** follow from the arithmetic, as in NumPy: a NaN or an infinity among the values gives NaN.
- **Errors:**
  - `EmptyArray("var")` or `EmptyArray("std")` for an empty array, or an axis of length 0, as `mean`;
  - `AxisOutOfRange` and `RepeatedAxis` as `mean_axes`;
  - **a new `BadCorrection(reason)`** when `correction` is negative or not finite, or when `N − correction` isn't above 0, so nothing could be divided by.
- Export the six functions; a doc comment each; update the design and the changelog; remove the item from `TODO.md`.

### Must NOT Do

- No integer arrays: `mean` and the array API take floats only.
- No weights, and no `nanvar` / `nanstd` (NaN left out of the count).
- No single-pass (Welford) method: two passes are NumPy's and keep more precision, since the differences are taken from the finished mean.

## DESIGN

`src/statistics.la` holds the six functions. It's a new file, since `reduce_axis.la` is at 301 lines. One package helper, `spread(values, correction)`, gives the variance of one lane's values by the steps above, using `Float`'s pairwise `add_up`. The whole-array functions apply it to `a.values()`. The `_axes` functions apply it to each lane from `lanes`, through `each_checked`, as `mean_axes` does. `std` is `var` followed by `sqrt`, value by value. `correction` is checked first, then `N − correction` with `N` the lane's length, before anything is summed.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5's `var` and `std`:

- **The array API's names and parameter order**, `std(x, axis, correction, keepdims)`, with `correction` written out, since Lugha has no defaults. Following the standard's name over NumPy's `ddof`.
- **An error where NumPy gives NaN or infinity with a warning.** NumPy gives NaN for `var([1.0], ddof=1)` and `inf` for `var([1, 2], ddof=3)`. glowworm's `mean` already refuses an empty array rather than give NaN, so `N − correction ≤ 0` is `BadCorrection` and an empty array is `EmptyArray`.
- **A negative correction is refused**, which NumPy allows (`ddof=-1` divides by `N + 1`). It has no meaning as degrees of freedom, so it's most likely a mistake.
- **NumPy's two-pass steps**, so results match it to the bit: `var(x)` and `var_axis` along the last axis equal NumPy's exactly, and along other axes they're at least as accurate, as `sum_axis` and `mean_axis` are.
- **A new file, `statistics.la`**, keeping `reduce_axis.la` well under the line limit and grouping the spread functions apart from the plain reductions.

## TESTS

In `test/statistics_test.la`, each expected value from NumPy:

- [ ] `var` and `std` of `[2, 4, 4, 4, 5, 5, 7, 9]` with corrections 0, 1 and 1.5: `4.0`, `2.0`, `4.571428571428571` and `2.2188007849009166`.
- [ ] `var` of `[1e9 + 1, 1e9 + 2, 1e9 + 3]` is `0.6666666666666666`, kept precise by the two passes.
- [ ] `var_axis` along 0 and 1 (with `keep`) and `std_axis` along -1 of a `[2, 3]` array; `var_axes` over both axes; `std_axes` over `[0, 2]` of a `[2, 3, 4]` array.
- [ ] A 0-D array gives 0; NaN or infinity among the values gives NaN.
- [ ] `EmptyArray` for an empty array and an axis of length 0; `BadCorrection` for a negative, a NaN, and a too-large correction, whole and along an axis; `AxisOutOfRange` and `RepeatedAxis`.
- [ ] For 1 000 values drawn from `normal(mut rng, 5.0, 3.0, …)`, `std` is within 0.2 of 3.
- [ ] The new error's message.

## ACCEPTANCE

- [ ] The six functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, design and TODO updated
