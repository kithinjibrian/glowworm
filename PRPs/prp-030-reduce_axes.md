## FEATURE: Reduce over several axes at once, with `sum_axes` and the rest

## OBJECTIVE

A caller reduces over any set of axes in one call, as the array API's tuple of axes does: `sum_axes(a, [0, 2], false)` adds up everything but axis 1. The result is what reducing one axis after another gives, without the arrays in between.

```lugha
let c = gw.reshape(gw.arange(0, 24, 1)?, [2, 3, 4])?;
gw.sum_axes(c, [0, 2], false)?        // array([ 60,  92, 124])
gw.sum_axes(c, [2, 0], true)?         // array([[[ 60], [ 92], [124]]]): order doesn't matter
gw.max_axes(c, [-1, 0], false)?       // array([15, 19, 23])
gw.sum_axes(c, [0, 1, 2], false)?     // array(276): every axis
gw.sum_axes(c, [], false)?            // c: no axis reduced

gw.sum_axes(c, [0, 0], false)         // Err(RepeatedAxis([0, 0], [2, 3, 4]))
gw.sum_axes(c, [0, 3], false)         // Err(AxisOutOfRange(3, [2, 3, 4]))
```

## CONTEXT

- Read first: `src/reduce_axis.la` (`lanes`, `Lanes`, `each`, `each_checked`), `test/reduce_axis_test.la`, and the design's section "Reductions".
- Changes `src/reduce_axis.la`, `src/lib.la`, `docs/design.md`, `CHANGELOG.md` and `TODO.md`; adds `test/reduce_axes_test.la`.
- The design rules this builds:
  - **Along an axis, the name gains `_axis`**, since Lugha has no default arguments; one function per meaning.
  - **Each lane is reduced by the whole-array rules**: floats summed pairwise, integer totals checked, `EmptyArray` for an empty lane of `min`, `max` or `mean`.
  - **A `keep` flag** leaves each reduced axis as length 1.
  - **Axis errors**: `AxisOutOfRange` naming the axis, `RepeatedAxis` naming the list, as `permute_dims` and `squeeze` report them.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `sum_axes`, `prod_axes`, `min_axes`, `max_axes`, `mean_axes`, `all_axes` and `any_axes`, each `(a, axes: i64[], keep: bool)`, with the bounds and results of their `_axis` forms:
  - **The lanes:** the values whose kept indexes are equal, in row-major order over the reduced axes, in increasing axis order whatever order `axes` gives them in.
  - **The result:** the kept axes in their order, plus the reduced ones as length 1 with `keep`.
  - **`mean_axes`** divides by the product of the reduced lengths.
- **Over all axes**, a lane is every value in row-major order, so the result is the whole-array reduction as a 0-D array (with `keep`, all length 1), a float `sum` included to the last bit.
- **An empty list** reduces nothing: each value is its own lane, so the values come back as the reduction of one value gives them, as NumPy's `axis=()` does.
- **Errors:**
  - `AxisOutOfRange(axis, shape)` for the first entry outside `a`'s axes, counting back from -1;
  - `RepeatedAxis(axes, shape)` when two entries name the same axis;
  - `EmptyArray(name)` from `min`, `max` and `mean` when a reduced axis has length 0, even with no lanes;
  - `Overflow` at the index in `a` where a lane's running total stopped fitting.
- `lanes` is generalised to a list of axes, and the `_axis` functions call it with one, so they behave exactly as now.
- Export the seven; a doc comment each; update the design and the changelog; remove the item from `TODO.md`.

### Must NOT Do

- **No `argmin_axes` or `argmax_axes`:** the array API and NumPy take one axis for these, since a position over several axes has no single number along them.
- No change to the `_axis` functions or the whole-array reductions.
- No new error variant.

## DESIGN

`Lanes` keeps each lane's start in `a`'s row-major values and replaces the single stride by a **pattern**: the offsets, from a lane's start, of its values in order. The pattern is the same for every lane, since every lane is read from the same standard layout. For axes `r₁ < … < rₖ` the pattern runs over their indexes in row-major order, each giving `Σ jᵢ · strideᵢ`, where `strideᵢ` is the row-major stride of axis `rᵢ` in `a`. The starts run over the kept axes in the same way. A lane's values are `values[start + pattern[j]]`, and an overflow at position `j` of a lane is at `index_of(start + pattern[j], shape)`. One axis gives the pattern `0, stride, 2·stride, …`, as now.

`lanes(a, axes, keep)` checks the axes first: each normalised, or `AxisOutOfRange` with the entry as given; a repeat, `RepeatedAxis`. An empty pattern product (a reduced axis of length 0) gives lanes of no values; `non_empty` turns that into `EmptyArray` for the reductions that need values.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5:

- **New names ending `_axes`**, not a changed `_axis`: one axis is the common case and stays `sum_axis(a, 1, false)`, and the plural says what the list is. It follows the rule already written: Lugha has no overloading, so each signature gets its own name.
- **Axis order doesn't matter**, as in NumPy: `[2, 0]` reduces as `[0, 2]`, and lanes are read in increasing axis order.
- **An empty list reduces nothing**, as NumPy's `axis=()` does, rather than being an error: `sum_axes(a, [], false)` gives `a`'s values, each summed alone (so `-0.0` gives `0.`, as NumPy gives).
- **Floats over all axes are NumPy's to the bit**, since the lane is the whole array in row-major order, as `sum` adds it. Over some axes they are added pairwise along the lane, at least as accurate as NumPy, whose order there depends on memory layout, as the design already says for one axis.
- **`EmptyArray` only when a reduced axis is empty**: `min_axes` over `[0, 2]` of a `[2, 0, 3]` array gives an empty result, as NumPy does, since every lane has values.

## TESTS

In `test/reduce_axes_test.la`, each expected result from NumPy:

- [ ] `sum_axes` over `[0, 2]`, `[2, 0]` (the same), `[1, 2]` and `[0, 1, 2]` of a `[2, 3, 4]` array, with and without `keep`.
- [ ] `prod_axes`, `min_axes`, `max_axes` with negative axes, `mean_axes`, `all_axes` and `any_axes`, each on one case.
- [ ] Over every axis, a float `sum_axes` equals `sum` to the bit on an array where adding in order would differ.
- [ ] An empty list gives the values back; `[-0.0]` summed over `[]` gives `0.`.
- [ ] `AxisOutOfRange` and `RepeatedAxis`, including a repeat written once negative.
- [ ] `EmptyArray` from `min_axes` over an empty reduced axis; an empty result with no error over non-empty reduced axes; `sum_axes` over an empty axis gives zeros.
- [ ] `Overflow` at the index in `a` where a lane over two axes stopped fitting.
- [ ] Every `_axis` test passes unchanged.

## ACCEPTANCE

- [ ] The seven functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
