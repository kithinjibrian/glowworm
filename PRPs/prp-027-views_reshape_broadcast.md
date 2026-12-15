## FEATURE: Views, part 2: `reshape`, `flatten` and `broadcast_to` share values

## OBJECTIVE

`broadcast_to` gives an array that repeats the original's values through zero strides instead of copying them, and `reshape` and `flatten` share the original's values whenever its layout lets the new shape read them in the same order, as NumPy decides; otherwise they copy, as now. Callers see the same values as before, and a write to any array still never reaches another.

```lugha
let row = gw.arange(0, 1000, 1)?;
let grid = gw.broadcast_to(row, [1000, 1000])?;   // a million values, none copied
grid.get([999, 5])?                               // 5

let m = gw.reshape(gw.arange(0, 12, 1)?, [3, 4])?;
let t = gw.matrix_transpose(m)?;
gw.reshape(t, [2, 2, 3])?    // shares t's values: [[[0, 4, 8], [1, 5, 9]], [[2, 6, 10], [3, 7, 11]]]
gw.reshape(t, [12])?         // copies: no strides read t in that order; [0, 4, 8, 1, …, 11]
gw.flatten(gw.slice(m, [gw.Slice.All, gw.Slice.Range(0, 4, 2)])?)
                             // shares: [0, 2, 4, 6, 8, 10]

let mut g = grid;
g.set([0, 0], -1)?;          // g gets its own million values; grid and row unchanged
```

## CONTEXT

- Read first: `src/array.la` (`view`, `values`, `own`, `standard`), `src/manip.la` (`reshape`, `flatten`), `src/broadcast.la` (`broadcast_to`), `test/view_test.la`, and the design's section "Views".
- Changes `src/manip.la`, `src/broadcast.la`, `docs/design.md` and `TODO.md`; adds tests to `test/view_test.la`.
- The design rules this builds:
  - **Views share a buffer through strides and an offset**; a stride of 0 repeats values along an axis, which is how broadcasting avoids copies.
  - **Logical order stays row-major whatever the strides**: a reshape reads and fills values in row-major order, view or copy.
  - **Writing into a view gives it its own values first**, so a write to a broadcast can't reach the values it repeats.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **`broadcast_to`** gives a view: each axis it adds, and each length-1 axis it stretches, has stride 0; the others keep their strides; the offset is unchanged. Its checks and errors are as now.
- **`reshape`** gives a view when NumPy's no-copy rule (`_attempt_nocopy_reshape`, for row-major order) finds strides for the new shape, and otherwise builds an array from the values, as now:
  - Length-1 axes of the old shape are set aside. The old and new lengths are then grouped from the left into runs with equal products.
  - Within each group the old axes must be contiguous with each other: each stride equals the next axis's length times its stride. A group that fails means a copy.
  - The new axes of a group take strides from the group's last old stride, each one to the left multiplied by the length to its right. New length-1 axes take the stride of the axis after them, or 1 at the end, since they're never stepped.
  - An array with no values reshapes to a fresh empty array; a 0-D array or one with only length-1 axes reshapes as a view.
  - Its checks and errors are as now, `-1` included.
- **`flatten`** is `reshape` to one axis, so it shares under the same rule.
- Every existing test passes unchanged.
- Update the design and the changelog; remove the item from `TODO.md`.

### Must NOT Do

- No change to operations that broadcast their inputs (`add`, comparisons, `where`, `clip` and the rest): they read positions through their own broadcast and build the result, as now. Only `broadcast_to` returns a view.
- No `copy` function or way to ask for a copy: a caller can't tell a view from a copy except by cost.
- No reshape in column-major order: glowworm has none.

## DESIGN

**`broadcast_to`** builds strides for the target shape from `a.strides()`, lined up from the right: an axis `a` doesn't have, or where its length is 1 and the target's isn't, gets 0. Then `view(a, shape, strides, a.offset())`. The `view` check holds, since a stride of 0 reaches no further. `broadcast_positions` stays: the elementwise operations use it.

**`reshape`** keeps its checks and works out the final shape, then asks a helper `nocopy_strides(old_shape, old_strides, new_shape): Option<i64[]>`, a port of NumPy's `_attempt_nocopy_reshape` in C order. `Some(strides)` gives `view(a, new_shape, strides, a.offset())`; `None` gives `trusted(new_shape, a.values())`, which copies only when `a` is a view, as now. An array in the standard layout always gets `Some`, so reshaping one stays as cheap as it is now.

**Writes** need nothing new: an array with a zero stride on a longer axis isn't in the standard layout, so the write rule from part 1 gives it its own values first.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5 with `np.shares_memory`:

- **NumPy's rule, ported**, not "share only when the array is in the standard layout": the port also shares for reshapes of row slices, strided slices and transposes when the order allows. `m.T` to `[2, 2, 3]` shares, `m.T` to `[12]` copies; `m[:, ::2]` to `[6]` shares; `m[::-1]` to `[3, 2, 2]` shares and to `[12]` copies.
- **`flatten` shares too**, unlike NumPy's `flatten`, which always copies. NumPy copies so that writes to the result can't reach the original, and glowworm's writes never reach another array anyway, so sharing changes only the cost. Its result is then what NumPy's `ravel` gives.
- **A 0-D array reshapes as a view**; NumPy's `m[2, 3]` is a scalar, not an array, so its "copy" there doesn't apply.
- **Elementwise operations keep their own broadcasting**: a view would still be read value by value, so it would save nothing there.
- **The saving from `broadcast_to` is mostly to `get` and later views**: an operation given a broadcast view gathers its values once, as it gathered the copy before. Elementwise and reduction loops that read through strides directly stay a later optimisation, for when a use needs them.

## TESTS

In `test/view_test.la`, each expected result from NumPy:

- [ ] `broadcast_to` adds and stretches axes: values, `get` at far indexes, and a broadcast of a slice and of a transpose.
- [ ] A write to a broadcast view changes one value, and leaves the original unchanged.
- [ ] Reshapes that share: a row slice to `[4, 3]`, `m[:, ::2]` to `[6]`, `m.T` to `[2, 2, 3]` and `[4, 1, 3]`, `m[::-1]` to `[3, 2, 2]`, a broadcast's slice to `[3, 2]`.
- [ ] Reshapes that copy give NumPy's values: `m.T` to `[12]`, `cube[:, 1]` to `[8]`, `m[::-1]` to `[12]` and `[-1, 6]`, a broadcast to `[12]`.
- [ ] `flatten` of a transpose, of a strided slice and of a broadcast.
- [ ] Reshapes of a 0-D view to `[1, 1]`, and of an empty view to `[0, 6]`.
- [ ] Writes to a reshaped view leave the original unchanged, and the other way round.
- [ ] Every existing test passes unchanged.

## ACCEPTANCE

- [ ] `broadcast_to` returns a view; `reshape` and `flatten` share as NumPy decides; callers see no change
- [ ] Broadcasting a row to `[1000, 1000]` and reading from it takes far less time than before, measured as in part 1
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
