## FEATURE: Pick and write values by a mask, with `extract` and `set_mask`

## OBJECTIVE

A caller picks the values where a bool array is true, and writes into just those places, as NumPy's `a[mask]` and `a[mask] = values` do: the first half of NumPy's advanced indexing. Picking by lists of positions (`take`) is the next PRP.

```lugha
let m = gw.reshape(gw.arange(0, 12, 1)?, [3, 4])?;
let threes = gw.map(m, fun(v) = v % 3 == 0);
gw.extract(m, threes)?                     // array([0, 3, 6, 9])
gw.extract(m, gw.from([3], [true, false, true])?)?
                                           // array([[ 0,  1,  2,  3],
                                           //        [ 8,  9, 10, 11]]): rows

let mut a = m;
a.set_mask(threes, gw.full([], -1)?)?      // a is array([[-1,  1,  2, -1],
                                           //             [ 4,  5, -1,  7],
                                           //             [ 8, -1, 10, 11]])
a.set_mask(threes, gw.from([4], [10, 20, 30, 40])?)?
                                           // one value per true place, in row-major order

gw.extract(m, gw.from([2], [true, false])?)
                                           // Err(CantMask([2], [3, 4]))
```

## CONTEXT

- Read first: `src/array.la` (`set_slice`, `own`), `src/slicing.la`, `src/compare.la` (`where`, the comparisons that make masks), `src/error.la`, and the design's section "Reading and slicing".
- Changes `src/array.la`, `src/error.la`, `src/lib.la`, `docs/design.md`, `CHANGELOG.md` and `TODO.md`; adds `src/mask.la` and `test/mask_test.la`.
- The design rules this builds:
  - **Writing into part of an array is an explicit method**, as `set_slice` is, and a write never reaches another array.
  - **A bad input is a value**: a mask that doesn't fit is an error naming both shapes.
  - **Row-major order** decides the order of picked values.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **`extract(a, mask)`** gives the values where `mask` is true, as the array API's boolean indexing gives them:
  - `mask`'s shape is the leading axes of `a`'s shape: all of them, some, or none (a 0-D mask).
  - The result's shape is `[count]` followed by the axes `mask` doesn't cover, where `count` is how many values of `mask` are true.
  - The picked parts come in `mask`'s row-major order. The result is a new array, since the values picked depend on the mask.
- **`set_mask(mut self, mask, values)`**, a method beside `set_slice`, writes `values` into the places `extract` would pick:
  - `values` are broadcast to the shape `extract` would give, so one value written everywhere is a 0-D array, and `[count]` values go one to each true place.
  - The whole call is checked before the first write, so on an error the array is unchanged.
  - A view gets its own values first, as with `set_slice`; `values` are read as they were when called.
- **A new error, `CantMask(mask_shape, shape)`**, for a mask with more axes than the array, or one whose lengths differ from the array's leading lengths.
- Errors from `set_mask`: `CantMask` as `extract`; `CantBroadcastTo` when `values` can't be broadcast to the picked shape.
- Edge shapes: an all-false mask gives `[0, …]`; an empty array with an empty mask gives an empty result; a 0-D mask gives `[1, …a's shape]` when true and `[0, …]` when false, as NumPy does.
- Export `extract`; a doc comment for each item; update the design and the changelog. The `TODO.md` item becomes "Picking by lists of positions: `take`".

### Must NOT Do

- **No masks inside `slice`'s items**: a `Slice` names one axis, and a mask spans several. Mixing masks with slices is where NumPy's rules surprise most, and it isn't needed for this.
- **No lists of positions**: `take` is the next PRP.
- No `nonzero` or `argwhere` (the positions where a mask is true), and no `compress` along one axis: not asked for yet.
- No NumPy `place` or `putmask` (values cycled to fit): `set_mask` broadcasts, as `a[mask] = values` does.

## DESIGN

`src/mask.la` holds a package function `masked(shape, mask_shape)` that checks the shapes (`CantMask` when `mask_shape.len > shape.len` or any leading length differs) and gives the block size: the product of the axes the mask doesn't cover. `extract` walks the mask's row-major values and, for each true one at position `p`, copies the `block` values from `p · block` of `a.values()`. The result's shape is `[count] + shape[mask.len..]`.

`set_mask` lives in `array.la`, as methods must. It checks the shapes with `masked`, counts the true values, and broadcasts `values` to `[count] + rest`, all before writing. Then it calls `own()` and writes each block in place, in order.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5:

- **Two PRPs: masks now, lists of positions next.** Each is a piece that can be built and reviewed in one sitting. Masks also come first because the comparisons already make them.
- **The name `extract`**, after NumPy's `np.extract(condition, arr)`, which gives the same result when the mask has the array's whole shape. It is spelled as a function because Lugha has no indexing syntax to overload. NumPy's `extract` also flattens a mask of another shape with the same size. glowworm refuses that, since a mask that doesn't line up with the axes is more likely a mistake.
- **A mask over leading axes picks rows or blocks**, as NumPy's `a[mask]` and the array API do, rather than only whole-shape masks. It costs one multiplication, and `m[[true, false, true]]` picking rows is common.
- **`set_mask` broadcasts `values`**, as NumPy's `a[mask] = values` does, rather than cycling them as `np.place` does. Cycling would hide a wrong count, while broadcasting gives `CantBroadcastTo`.
- **A new error variant `CantMask`.** No existing error says "this mask doesn't fit this array", and the rule that a bad input is a value requires one that names both shapes.
- **The result is always a new array**, never a view: which values it holds depends on the mask, so no strides can describe it.

## TESTS

In `test/mask_test.la`, each expected result from NumPy:

- [ ] A whole-shape mask picks values in row-major order; an all-false mask gives an empty `[0]`.
- [ ] A mask over the first axis picks rows; one over the first two axes of a `[2, 3, 4]` array picks blocks.
- [ ] A 0-D mask, true and false.
- [ ] `CantMask` for a mask too long on an axis, too short, with too many axes, and with lengths swapped.
- [ ] Masks made by a comparison, and masks of views (a transposed array with a transposed mask).
- [ ] `set_mask` with one value, with one value per true place, and with rows broadcast into picked rows.
- [ ] `set_mask` errors (`CantMask`, `CantBroadcastTo`) leave the array unchanged.
- [ ] `set_mask` on a view leaves the original unchanged, and writing a copy of the array into itself reads the values as they were.
- [ ] An empty array with an empty mask.

## ACCEPTANCE

- [ ] `extract` and `set_mask` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
