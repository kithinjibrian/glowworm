## FEATURE: Pick and write by lists of positions, with `take` and `set_take`

## OBJECTIVE

A caller picks positions along one axis, in any order and with repeats, as the array API's `take` and NumPy's integer-array indexing do, and writes to those positions with a method beside `set_slice` and `set_mask`. This finishes the advanced indexing NumPy users reach for most.

```lugha
let m = gw.reshape(gw.arange(0, 12, 1)?, [3, 4])?;
gw.take(m, gw.from([3], [2, 0, 2])?, 0)?   // array([[ 8,  9, 10, 11],
                                           //        [ 0,  1,  2,  3],
                                           //        [ 8,  9, 10, 11]])
gw.take(m, gw.from([2], [-1, 1])?, 1)?     // array([[ 3,  1],
                                           //        [ 7,  5],
                                           //        [11,  9]])
gw.take(m, gw.full([], 1)?, 0)?            // array([4, 5, 6, 7]): a 0-D index drops the axis

let mut a = m;
a.set_take(gw.from([2], [2, 0])?, 0, gw.full([], -1)?)?
                                           // rows 2 and 0 become -1
gw.take(m, gw.from([2], [0, 3])?, 0)       // Err(AtOutOfRange(3, 0, [3, 4]))
```

## CONTEXT

- Read first: `src/mask.la` (`extract`), `src/array.la` (`set_slice`, `set_mask`, `own`), `src/manip.la` (`normalize_axis`), `src/error.la`, and the design's section "Reading and slicing".
- Changes `src/array.la`, `src/lib.la`, `docs/design.md`, `CHANGELOG.md` and `TODO.md`; adds `src/take.la` and `test/take_test.la`.
- The design rules this builds:
  - **Writing into part of an array is an explicit method**, checked in full before the first write; a write never reaches another array.
  - **Negative positions count from the end**, as everywhere else; one outside the axis is an error naming it.
  - **Names follow the array API standard**: `take(x, indices, axis)`.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **`take(a, indices: NdArray<i64>, axis)`** gives, along `axis`, the positions in `indices`:
  - Positions may come in any order and repeat, and negative ones count from the end.
  - The result's shape is `a`'s axes before `axis`, then `indices`' shape, then `a`'s axes after `axis`, as NumPy's `take` gives it. A one-axis `indices` keeps the rank; a 0-D one drops the axis.
  - The result is a new array.
- **`set_take(mut self, indices, axis, values)`**, a method, writes `values` to the places `take` would read:
  - `values` are broadcast to the shape `take` would give.
  - A position named twice keeps the last value written to it in row-major order, as NumPy's assignment does.
  - The whole call is checked before the first write, so on an error the array is unchanged.
  - A view gets its own values first, and `values` are read as they were when called.
- **Errors:**
  - `AxisOutOfRange(axis, shape)` when `axis` isn't one of `a`'s, a 0-D `a` included;
  - `AtOutOfRange(position, axis, shape)` holding the first position, in `indices`' row-major order, outside the axis, as `slice` reports an `At`;
  - from `set_take` only, `CantBroadcastTo` when `values` can't be broadcast.
- **Edge shapes:**
  - Empty `indices` give an empty result along the axis.
  - Taking any position from an axis of length 0 is `AtOutOfRange`.
  - A 0-D `indices` drops the axis.
- Export `take`; a doc comment for each item; update the design and the changelog; remove the item from `TODO.md`.

### Must NOT Do

- **No index arrays inside `slice`'s items**, and none on several axes at once: those are NumPy's rules that surprise most, combining several index arrays by broadcasting and moving axes about.
- **No `take_along_axis` or `put_along_axis`**: those pick a different position per lane, and are their own piece.
- No flat `take` with no axis: Lugha has no default arguments, and `take(flatten(a), indices, 0)` says it.
- No NumPy `mode` (wrap or clip): a position outside the axis is an error, as the rule says.

## DESIGN

`src/take.la` holds a package function `placed(shape, indices, axis)`. It checks the axis and every position, turns negative positions around, and gives the result's shape and the row-major positions in `a` of every value `take` reads. With `outer` the product of the axes before `axis`, `length` its length and `inner` the product of those after, the result walks `outer`, then the positions, then `inner`: position `(o · length + p) · inner + k`.

`take` reads `a.values()` at those positions. `set_take`, in `array.la`, calls `placed` and broadcasts `values` to the shape, then calls `own()` and writes in order, so a later repeat overwrites an earlier one.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5:

- **`indices` is an array of any shape**, as NumPy's `take` takes it. The array API asks only for one axis, and any shape includes that. It is an `NdArray<i64>`, not an `i64[]`, so that positions computed by glowworm, such as `argmax_axis`'s, go straight in.
- **The axis is always given**: Lugha has no default arguments, and the array API also requires it once the array has more than one axis.
- **A position outside the axis is an error**, reusing `AtOutOfRange`, since it says exactly that: a position, its axis and the shape. No new error variant is needed.
- **Repeated positions in a write keep the last value**, as NumPy's assignment does in practice. The array API leaves this open, and row-major order makes "last" well defined.
- **The write is a method named `set_take`**, beside `set_slice` and `set_mask`: one method per way of naming a part. NumPy's `put` takes flat positions and cycles values, while `a[:, idx] = v` broadcasts, and glowworm follows the broadcasting form.

## TESTS

In `test/take_test.la`, each expected result from NumPy:

- [ ] Rows in a new order with a repeat; columns with a negative position; along the middle axis of a `[2, 3, 4]` array.
- [ ] A `[2, 2]` `indices` along the last axis gives a `[3, 2, 2]` result; a 0-D `indices` drops the axis.
- [ ] Empty `indices` give a `[0, 4]` or `[3, 0]` result.
- [ ] `AtOutOfRange` for a position too large, and for one too negative; `AxisOutOfRange`, including on a 0-D array; any position from an empty axis.
- [ ] `take` from a view (a transpose, a reversed slice).
- [ ] `set_take` with one value, with a row per position, and with values per column; a repeated position keeps the last value.
- [ ] `set_take` errors leave the array unchanged; a write to a view leaves the original unchanged; writing the array's own values back reads them as they were.

## ACCEPTANCE

- [ ] `take` and `set_take` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
