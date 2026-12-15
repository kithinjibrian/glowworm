## FEATURE: Reduce a whole array to one value: sum, product, min, max, mean, argmin, argmax, all and any

## OBJECTIVE

A caller reduces every value of an array to one value: its total, product, smallest, largest, mean, the position of its smallest or largest, or whether all or any of a `bool` array hold. Each gives a plain value, not a 0-D array.

```lugha
let m = gw.from([2, 3], [3, 1, 4, 1, 5, 9])?;
gw.sum(m)?          // 23
gw.prod(m)?         // 540
gw.min(m)?          // 1
gw.max(m)?          // 9
gw.argmin(m)?       // 1: the first 1, counted in row-major order
gw.argmax(m)?       // 5
gw.mean(gw.from([3], [1.0, 2.0, 4.0])?)?   // 2.3333333333333335

let flags = gw.from([3], [true, false, true])?;
gw.all(flags)       // false
gw.any(flags)       // true

let none = gw.zeros<i64>([0])?;
gw.sum(none)?       // 0, and prod gives 1, all true, any false
gw.max(none)        // Err(EmptyArray("max")): "can't take the max of an empty array"
gw.sum(gw.from([2], [i64.MAX, 1])?)    // Err(Overflow([1]))
```

## CONTEXT

- Read first: `src/scalar.la`, `src/compare.la`, `src/arith.la`, and the design's sections "Element types", "Reductions" and "Names".
- Adds `src/reduce.la` and `test/reduce_test.la`; changes `src/scalar.la`, `src/error.la`, `src/lib.la`, `test/error_test.la`, `test/create_test.la` and `docs/design.md`.
- The design rules this builds:
  - **Over an empty array, `sum` gives 0, `prod` 1, `all` true and `any` false**; `min`, `max`, `argmin`, `argmax` and `mean` have no such value, so they return an error.
  - **`argmin` and `argmax` give the first position on a tie.**
  - **A float `sum` adds in pairs, as NumPy does**, to keep rounding error small.
  - **Integer arithmetic on values is checked**, returning an error naming the position that failed.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- In `src/reduce.la`, each `public` and documented:
  - `sum<T: Scalar>(a): Result<T, ArrayError>`: the total; `T.zero()` for an empty array.
  - `prod<T: Scalar>(a): Result<T, ArrayError>`: the product, in row-major order; `T.one()` for an empty array.
  - `min<T: Num>(a)` and `max<T: Num>(a)`: `Result<T, ArrayError>`.
  - `argmin<T: Num>(a)` and `argmax<T: Num>(a)`: `Result<i64, ArrayError>`, the position in row-major order, as the array API counts it.
  - `mean<T: Float + Scalar>(a): Result<T, ArrayError>`: the sum divided by the count, for floats only, as the array API defines it.
  - `all(a: NdArray<bool>): bool` and `any(a: NdArray<bool>): bool`: can't fail, so no `Result`.
- An integer `sum` or `prod` that stops fitting is `Overflow` holding the index of the value where the running total stopped fitting, adding or multiplying in row-major order.
- A float `sum` is NumPy's pairwise summation, giving NumPy's result to the last bit; a sum of only zeros is `0.0`, as NumPy gives.
- NaN: `min` and `max` give NaN when any value is NaN; `argmin` and `argmax` give the position of the first NaN; `sum`, `prod` and `mean` follow IEEE 754.
- Of equal values, `min` and `max` give the later one, so `min` of `[0.0, -0.0]` is `-0.0`, as NumPy gives; `argmin` and `argmax` give the earlier position.
- `min`, `max`, `argmin`, `argmax` and `mean` of an empty array are a new variant, `EmptyArray(string)`, holding the function's name.
- `Scalar` gains a method with a default body: `add_up(values: Self[]): Result<Self, i64>` adds in order, giving the position where the total stopped fitting; the `f64` impl replaces it with the pairwise sum. `Float` gains `from_i64(n: i64): Self`, which `mean` divides by.
- Export the nine functions; update the design; add them to the changelog.

### Must NOT Do

- No reductions along an axis or `keepdims`: the next PRP.
- No `all` or `any` of numbers (truthiness): glowworm has no implicit conversion to `bool`; compare first, as in `all(greater(a, zero)?)`.
- No integer `mean`: the array API defines it for floats; an integer array is converted first, when conversion exists.
- No `unravel_index` to turn a position into an index: with indexing helpers, later.

## DESIGN

`sum` calls `T.add_up(a.values())` and turns a failed position into its index. The default body adds in order with `checked_add`. The `f64` impl replaces it with NumPy's pairwise summation, ported exactly: fewer than 8 values are added in order; up to 128 go into 8 running totals combined as `((r0 + r1) + (r2 + r3)) + ((r4 + r5) + (r6 + r7))`, with the remainder added after; above 128 the values split at half, rounded down to a multiple of 8, and each half is summed so. The result is added to `0.0`, so a sum of only zeros is `0.0`. A scratch program gave NumPy 2.5.5's sum to the last bit at 5, 10, 100, 130, 300, 1000 and 4099 values, where adding in order differed from NumPy at most of those sizes.

`min` and `max` fold the values from the left with the helpers `maximum` and `minimum` use, which carry NaN and take the later of two equal values. `argmin` and `argmax` keep the first position whose value is NaN or below (above) the best so far.

`mean` is `sum`, divided by the count converted with `from_i64`.

## CALLS MADE IN DISCOVERY

- **Whole-array reductions take the standard's plain names and give a plain value**, not a 0-D array: a Lugha caller wants the number, and Lugha has no default arguments, so `sum(a)` can't also take an axis. Reductions along an axis will be `sum_axis(a, axis, keep)` and so on, as Rust ndarray names them. The design records this.
- **`argmin` and `argmax` give a row-major position**, as the array API and NumPy do for a whole array.
- **Summing goes through `Scalar.add_up`, with a default body,** so a caller's own `Scalar` type needs no change, and `f64` adds pairwise. Alternative: pairwise for every type, which leaves no meaningful index for an integer overflow.
- **An integer sum fails when a running total in row-major order doesn't fit**, even if a later value would bring it back: `[i64.MAX, 1, -5]` is `Overflow([1])`. Anything else needs wider integers. NumPy wraps silently.
- **`Float` gains `from_i64`**, so a caller's own `Float` type must add it, as it added the five functions. The design already listed it for `mean`.
- **`EmptyArray` holds the function's name**, so one variant serves all five: "can't take the max of an empty array".
- **`all` and `any` take `bool` arrays only**: see Must NOT Do.
- **Reductions live in their own module, `reduce.la`**, where the axis forms will join them.

## TESTS

In `test/reduce_test.la`:

- [ ] Each of the nine on a small 2-D array, worked out by hand.
- [ ] `sum`, `prod`, `all` and `any` of an empty array give 0, 1, true and false; `min`, `max`, `argmin`, `argmax` and `mean` of one are `EmptyArray` with their names.
- [ ] A 0-D array reduces to its one value, and `argmax` of it to 0.
- [ ] Integer `sum` and `prod` overflow give `Overflow` at the index where the running total stopped fitting, in a 2-D array; `[i64.MAX, 1, -5]` overflows at `[1]`.
- [ ] A float `sum` of 300 values made by a formula gives NumPy's result to the last bit, which adding in order doesn't; one of 5 values gives the in-order result.
- [ ] A sum of `[-0.0, -0.0]` is `0.0`.
- [ ] NaN: `min`, `max` and `sum` give NaN; `argmin` and `argmax` give the first NaN's position.
- [ ] Ties: `argmax` of `[1, 7, 7, 2]` is 1, `argmin` of `[3, 1, 1]` is 1; `min` of `[0.0, -0.0]` is `-0.0` and of `[-0.0, 0.0]` is `0.0`.
- [ ] `mean` of `[1.0, 2.0, 4.0]` is `2.3333333333333335`.
- [ ] A caller's own `Scalar` type (the test's `Cents`) sums with the default `add_up`.

In `test/error_test.la`:

- [ ] `EmptyArray` prints its message.

## ACCEPTANCE

- [ ] The nine functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
