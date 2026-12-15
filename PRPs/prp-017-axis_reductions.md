## FEATURE: Reduce an array along one axis, optionally keeping it as length 1

## OBJECTIVE

A caller reduces an array along one axis: column totals, row maxima, where each row's largest value is. The result has that axis removed, or kept with length 1 when `keep` is true, so it broadcasts back against the original.

```lugha
let m = gw.from([2, 3], [3, 1, 4, 1, 5, 9])?;
gw.sum_axis(m, 0, false)?       // array([ 4,  6, 13]): column totals
gw.sum_axis(m, 1, false)?       // array([ 8, 15]): row totals
gw.sum_axis(m, -1, true)?       // array([[ 8],
                                //        [15]]): shape [2, 1]
gw.max_axis(m, 1, false)?       // array([4, 9])
gw.argmax_axis(m, 1, false)?    // array([2, 2]): positions along the axis
gw.mean_axis(gw.from([2, 2], [1.0, 2.0, 3.0, 6.0])?, 0, false)?   // array([2.0, 4.0])
gw.all_axis(gw.from([2, 2], [true, false, true, true])?, 1, false)?  // array([false,  true])

// Centring each row: the kept axis broadcasts back.
let x = gw.from([2, 2], [1.0, 3.0, 2.0, 6.0])?;
gw.subtract(x, gw.mean_axis(x, 1, true)?)?   // array([[-1.0,  1.0],
                                             //        [-2.0,  2.0]])

gw.sum_axis(m, 2, false)                     // Err(AxisOutOfRange(2, [2, 3]))
gw.max_axis(gw.zeros<i64>([0, 3])?, 0, false)  // Err(EmptyArray("max"))
gw.max_axis(gw.zeros<i64>([0, 3])?, 1, false)? // array([]): no rows, so nothing to reduce
```

## CONTEXT

- Read first: `src/reduce.la`, `src/manip.la` (`normalize_axis`), `src/arith.la` (`index_of`), `src/scalar.la` (`add_up`), and the design's section "Reductions".
- Adds `src/reduce_axis.la` and `test/reduce_axis_test.la`; changes `src/reduce.la`, `src/lib.la` and `docs/design.md`.
- The design rules this builds:
  - **Along an axis, the name gains `_axis`**: `sum_axis(a, axis, keep)`.
  - **Reductions can keep the reduced axis as length 1.**
  - **An empty reduction with no value that changes nothing is an error**; `sum`, `prod`, `all` and `any` give 0, 1, true and false.
  - **A float `sum` adds in pairs; an integer total that stops fitting is an `Overflow`.**
  - **Axes may be negative, counting from the end**, as `squeeze` and `expand_dims` take them.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- In `src/reduce_axis.la`, each `public` and documented, taking `(a, axis: i64, keep: bool)` and returning `Result<NdArray<…>, ArrayError>`:
  - `sum_axis` and `prod_axis` for `T: Scalar`; `min_axis` and `max_axis` for `T: Num`; `mean_axis` for `T: Float + Scalar + Num`: giving `NdArray<T>`.
  - `argmin_axis` and `argmax_axis` for `T: Num`, giving `NdArray<i64>`: each position counted along the axis, as the array API gives it.
  - `all_axis` and `any_axis` on `NdArray<bool>`, giving `NdArray<bool>`.
- The result's shape is `a`'s with the axis removed, or with it set to 1 when `keep` is true.
- Each value is the whole-array reduction of one lane, the values along the axis with the other indexes fixed, with the same rules: NaN, ties, the later of equal values for `min` and `max`, the first position for `argmin` and `argmax`, floats summed pairwise.
- An axis outside `-ndim .. ndim - 1` is `AxisOutOfRange`, so a 0-D array refuses every axis.
- `min_axis`, `max_axis`, `argmin_axis`, `argmax_axis` and `mean_axis` along an axis of length 0 are `EmptyArray` with the whole-array name (`"max"`), even when the result would have no values, as NumPy refuses it. `sum_axis`, `prod_axis`, `all_axis` and `any_axis` give 0, 1, true and false for each lane.
- An integer `sum_axis` or `prod_axis` that stops fitting is `Overflow` holding the index in `a` where a lane's running total stopped fitting; of several lanes, the first in the result's row-major order.
- Export the nine functions; update the design; add them to the changelog.

### Must NOT Do

- No reducing over several axes at once (the array API's tuple of axes): one axis is what Rust ndarray offers, and several can be reduced one after another. A later PRP when a use asks.
- No new `Scalar` or `Float` methods: lanes go through the ones the whole-array reductions use.

## DESIGN

A package helper in `reduce_axis.la` splits `a` into lanes: for each position of the result in row-major order, the values along the axis, read with the strides of `a`'s row-major layout, together with where in `a` each came from. Each function reduces each lane with the whole-array logic, which `reduce.la` reshapes to work on a list of values (`T[]`) rather than an array: `fold`, `first_best` and a product over a list become package helpers, and `sum` already goes through `T.add_up(values)`. A lane's failed position becomes an index in `a`.

The result is made with `trusted`, its shape being `a`'s minus the axis, or with 1 there, whose size is the number of lanes.

Float lanes are summed pairwise, each lane on its own. Along the last axis this is NumPy's result to the last bit. Along other axes NumPy walks memory in an order that depends on the layout, which matches neither pairwise nor in-order adding; a scratch run of a `[300, 3]` array summed along axis 0 differed from both in the last digits. Pairwise per lane is at least as accurate, and doesn't depend on layout.

## CALLS MADE IN DISCOVERY

- **One axis, as an `i64`, and `keep` as a `bool`**, always written: Lugha has no default arguments. Alternative: an axis list, as the array API takes, see Must NOT Do.
- **`argmin_axis` and `argmax_axis` give positions along the axis**, as the array API and NumPy do; with `keep` they have the same shape as the other kept reductions.
- **An empty reduced axis is an error for the five with no neutral value even when the result is empty**, as NumPy decides: the rule is "nothing to take the max of", which holds for every lane.
- **Floats sum pairwise per lane**: NumPy's last-axis result exactly; for other axes, more accurate than matching NumPy's layout-dependent order.
- **The axis versions live in their own module, `reduce_axis.la`**, so `reduce.la` stays under 200 lines; they share its list helpers.

## TESTS

In `test/reduce_axis_test.la`:

- [ ] Each of the nine along axis 0 and axis 1 of a small `[2, 3]` array, worked out by hand.
- [ ] `keep` gives length 1 in the axis's place, and a kept mean broadcasts back in `subtract`.
- [ ] A negative axis counts from the end; a 3-D `[2, 3, 4]` array reduced along axis 1 has shape `[2, 4]` and the right values.
- [ ] An axis out of range, both ways, is `AxisOutOfRange`; a 0-D array refuses axis 0.
- [ ] Along an empty axis, `sum_axis`, `prod_axis`, `all_axis` and `any_axis` give 0, 1, true and false per lane; `min_axis`, `max_axis`, `argmin_axis`, `argmax_axis` and `mean_axis` are `EmptyArray`, also for shape `[0, 0]`; along a non-empty axis of an empty array, each gives an empty result.
- [ ] An integer overflow in the second lane is `Overflow` with its index in `a`.
- [ ] NaN in one lane gives NaN for `max_axis` there and that position for `argmax_axis`, leaving other lanes alone; ties give the first position.
- [ ] A float `sum_axis` along the last axis of a `[3, 300]` array gives NumPy's sums to the last bit.
- [ ] Reducing along an axis of length 1 gives the values themselves.

## ACCEPTANCE

- [ ] The nine functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
