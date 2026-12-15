## FEATURE: Searching: `searchsorted` and the `unique` functions

## OBJECTIVE

A caller finds where values would go in a sorted array, and finds an array's distinct values with how often each occurs, where each first appears and where each value went, as the array API's `searchsorted`, `unique_values`, `unique_counts`, `unique_inverse` and `unique_all` give them. This finishes sorting and searching.

```lugha
let edges = gw.from([4], [1.0, 2.0, 2.0, 3.0])?;
gw.searchsorted(edges, gw.from([3], [0.0, 2.0, 2.5])?, gw.Side.Left)?   // array([0, 1, 3])
gw.searchsorted(edges, gw.from([3], [0.0, 2.0, 2.5])?, gw.Side.Right)?  // array([0, 3, 3])

let x = gw.from([5], [3, 1, 3, 0, 1])?;
gw.unique_values(x)                       // array([0, 1, 3])
let all = gw.unique_all(x);
all.values                                // array([0, 1, 3])
all.indices                               // array([3, 1, 0]): where each first appears
all.inverse_indices                       // array([2, 1, 2, 0, 1]): x is values at these
all.counts                                // array([1, 2, 2])

gw.searchsorted(gw.full([2, 2], 1.0)?, edges, gw.Side.Left)
                                          // Err(NotOneAxis([2, 2]))
```

## CONTEXT

- Read first: `src/sorting.la` (`sort`, `sorted_positions`), `src/error.la`, and the design's section "Sorting".
- Changes `src/sorting.la` or adds `src/searching.la` (if `sorting.la` would pass 250 lines), and changes `src/error.la`, `src/lib.la`, `docs/design.md`, `CHANGELOG.md` and `TODO.md`; adds `test/search_test.la`.
- The design rules this builds:
  - **Sorting is stable with NaN last**; searching uses the same order.
  - **Names follow the array API standard**, each option a parameter, since Lugha has no default arguments.
  - **A bad input is a value**: an error naming the shape.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **`searchsorted<T: Num>(sorted: NdArray<T>, values: NdArray<T>, side: Side)`:**
  - Gives, for each of `values`, the position in `sorted` where it would go to keep `sorted` in order. The result has `values`' shape.
  - With `Side.Left` it's the first such position, and with `Side.Right` the last: the count of `sorted`'s values below, or not above, the value.
  - NaN counts as larger than everything, as sorting puts it last, so a NaN value goes before `sorted`'s NaNs (left) or after them (right).
  - It uses binary search, `O(log n)` per value.
- **`public enum Side { Left, Right }`** names the side, as the array API's `side="left"` / `"right"` do.
- **`sorted` must be sorted rising, NaN last**, as `sort` gives it. That isn't checked: checking would cost a pass over `sorted`, more than the search itself. Positions for an unsorted `sorted` are unspecified, as the standard says, but never a crash.
- **A new error `NotOneAxis(shape)`** for a `sorted` that isn't one-axis.
- **The `unique` functions** take an array of any shape and look at its values in row-major order. They return arrays, never errors:
  - `unique_values(a)`: the distinct values, sorted rising, NaN last.
  - `unique_counts(a)`: a `UniqueCounts<T>` holding `values` and `counts`.
  - `unique_inverse(a)`: a `UniqueInverse<T>` holding `values` and `inverse_indices`. `inverse_indices` has `a`'s shape, and reading `values` at it gives `a`.
  - `unique_all(a)`: a `UniqueAll<T>` holding `values`, `indices` (each value's first position in `a`'s row-major order), `inverse_indices` and `counts`.
- **Equal values are one value**, so `-0.0` and `0.0` are one, and the value kept is the one first in row-major order. **Every NaN is distinct**, as the standard says: each is its own value, counted once.
- **Edge shapes:** an empty `a` gives empty results, and a 0-D `a` gives one value.
- Export everything; a doc comment each; update the design and the changelog; remove the item from `TODO.md`.

### Must NOT Do

- **No `sorter`** (NumPy's positions that would sort `sorted`): `take(sorted, argsort(sorted, 0, false), 0)` says it.
- **No `axis` for the `unique` functions**: the standard's look at all values; NumPy's `unique(axis=…)` finds distinct rows, a piece of its own.
- **No `equal_nan` choice**: every NaN is distinct, as the standard says.
- No check that `sorted` is sorted, for the reason above.

## DESIGN

**`searchsorted`.** For each value `v`, a binary search over `sorted`'s values for the count of those `before(s, v)` (left) or not `before(v, s)` (right), where `before(x, y)` is `sort`'s rising comparison: false if `x` is NaN, true if `y` is NaN, else `x < y`.

**`unique_*`.** One stable `argsort` of `a`'s values in row-major order gives the positions in sorted order. Walking them, a new value starts wherever a position's value doesn't equal the previous one, and NaN never equals anything, so every NaN starts its own. Each value's first position is the first of its run, since the sort is stable, and `values` holds the value there. `counts` holds the run lengths. `inverse_indices` sets each position's run number, in `a`'s shape. The four functions share one helper giving all four, and each returns the parts it names.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5:

- **`Side` is an enum**, not a string or a `bool`, as `Slice` is: `gw.Side.Right` reads as the standard's `side="right"`, and a typo can't compile.
- **`sorted` isn't checked to be sorted**: a check would cost `O(n)` per call, more than the `O(log n)` per value searched, and NumPy and the standard don't check. An unsorted input gives unspecified positions, but never a crash, so the rule against crashing holds.
- **Every NaN is distinct in `unique_*`**, as the standard and NumPy 2's `unique_*` functions say: NaNs each appear once in `values`, with a count of 1.
- **The kept zero is the first in row-major order**, as NumPy's `unique_all` and `unique_inverse` give it. NumPy's `unique_values` can keep a different zero than its `unique_all` for the same input, `0.` against `-0.`. glowworm keeps one rule for all four, so `values` is the same whichever function gives it.
- **Structs with the standard's field names** (`values`, `indices`, `inverse_indices`, `counts`) for the results, as the standard's named tuples have. Lugha has no named tuples, and plain tuples would lose the names.
- **Found while building: NumPy 2.5's `unique_values` doesn't sort** (`[4, 1, 4, 2, 1, 9]` gives `[2, 1, 9, 4]`), as the standard allows. glowworm sorts, as this PRP says, so all four functions agree.
- **`inverse_indices` has `a`'s shape**, as NumPy 2 and the standard give it, not flattened.
- **A new error `NotOneAxis`**: no existing error says "this must have one axis".

## TESTS

In `test/search_test.la`, each expected result from NumPy:

- [ ] `searchsorted` left and right with ties, before the start and past the end; `values` of shape `[2, 2]` and 0-D.
- [ ] NaN in `sorted` and in `values`, both sides.
- [ ] `NotOneAxis` for a 2-D and a 0-D `sorted`; an empty `sorted` gives zeros.
- [ ] `unique_values` of integers and of floats with NaNs, signed zeros and repeats.
- [ ] `unique_counts`, `unique_inverse` (of a `[2, 4]` array, keeping its shape) and `unique_all` on the same float array: NaNs distinct, `-0.` kept when first.
- [ ] Reading `values` at `inverse_indices` gives `a` back; reading `a` at `indices` gives `values`.
- [ ] An empty array and a 0-D array; a view (a transpose) gives its values' order.

## ACCEPTANCE

- [ ] `searchsorted` and the `unique` functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
