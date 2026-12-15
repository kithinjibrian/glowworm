## FEATURE: Sort along an axis, with `sort` and `argsort`

## OBJECTIVE

A caller sorts an array's values along one axis, rising or falling, or gets the positions that would sort them, as the array API's `sort` and `argsort` do. Ties keep their order, and NaN goes last. This is the first half of sorting and searching. `searchsorted` and the `unique` functions are the next PRP.

```lugha
let x = gw.from([6], [3.0, 0.0 / 0.0, -0.0, 1.0, 0.0, 1.0])?;
gw.sort(x, -1, false)?       // array([-0.,  0.,  1.,  1.,  3., nan]): NaN last
gw.argsort(x, -1, false)?    // array([2, 4, 3, 5, 0, 1]): ties in their first order
gw.sort(x, -1, true)?        // array([ 3.,  1.,  1., -0.,  0., nan]): NaN last still

let m = gw.from([2, 3], [3, 1, 2, 1, 3, 1])?;
gw.sort(m, 0, false)?        // array([[1, 1, 1],
                             //        [3, 3, 2]])
gw.argsort(m, 1, true)?      // array([[0, 2, 1],
                             //        [1, 0, 2]])
gw.sort(gw.full([], 5)?, 0, false)
                             // Err(AxisOutOfRange(0, []))
```

## CONTEXT

- Read first: `src/reduce_axis.la` (`lanes`, `Lanes`), `src/compare.la` (how NaN compares), `src/manip.la` (`normalize_axis`), and the design's sections "Reductions" and "Names".
- Changes `src/lib.la`, `docs/design.md`, `CHANGELOG.md` and `TODO.md`; adds `src/sorting.la` (named so, since a module can't share a name with the function it exports) and `test/sort_test.la`.
- The design rules this builds:
  - **Names follow the array API standard**, and Lugha has no default arguments, so every option the standard gives a default is a parameter.
  - **An axis counts back from -1**; one outside the array is `AxisOutOfRange`.
  - **Operations touch nothing outside themselves**, and the result is a new array.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **`sort<T: Num>(a, axis, descending)`** gives `a` with each lane along `axis` sorted:
  - Rising, or falling with `descending`.
  - Ties keep the order they had (stable).
  - **NaN goes last, either way**, and NaNs keep their order among themselves.
  - `-0.0` and `0.0` are equal, so they keep their order.
- **`argsort<T: Num>(a, axis, descending)`** gives, in `a`'s shape, each value's position along `axis` in the order `sort` puts them: reading each lane at its positions gives `sort`'s lane. Ties and NaN are ordered as in `sort`.
- **Errors:** `AxisOutOfRange(axis, shape)` for an axis outside `a`'s, a 0-D `a` included, as the standard says.
- **Edge shapes:**
  - An empty axis, or an empty array, gives an empty result of `a`'s shape.
  - An axis of length 1 changes nothing.
  - Views read through as anywhere else.
- Export both; a doc comment each; update the design and the changelog. `TODO.md` gets "Searching: `searchsorted` and the `unique` functions" as the next item.

### Must NOT Do

- **No `stable` parameter**: sorting is always stable, which the standard's default asks for. An unstable sort would only lose information.
- **No sort with no axis** (NumPy's `axis=None`, which flattens): `sort(flatten(a), 0, false)` says it.
- **No `sort` for strings or bools**: `Num` is the bound, as NaN has to be found. Other `Ord` types would need a second function, since Lugha can't specialise.
- **No `kind`, `order` or `partition`.**

## DESIGN

`src/sorting.la` splits `a` into lanes with `reduce_axis`'s `lanes(a, [axis], true)`. Each lane is a list of values; with them come the lane's start and the shared pattern of offsets. Each lane's positions `0..n` are sorted by Lugha's stable `sort_by`, with this comparison:

```text
before(i, j) = if x[i] is NaN { false } else if x[j] is NaN { true }
               else if descending { x[i] > x[j] } else { x[i] < x[j] }
```

A value is NaN when it doesn't equal itself, which never holds for integers. `argsort` writes the sorted positions, and `sort` the values at them, back at the lane's places in a result of `a`'s shape: `start + pattern[k]` for the lane's `k`th place.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5 with `stable=True`:

- **The parameters are `(a, axis, descending)`**, the standard's own, all written out: Lugha has no default arguments.
- **Always stable**, as the standard's default. NumPy's own default (`quicksort`) isn't stable: there `np.sort` can put `0.` before `-0.`, while `stable=True` keeps their order. glowworm matches `stable=True`.
- **NaN last whether rising or falling**, as NumPy's `descending=True` does. A descending sort is the stable sort under the reversed comparison, not the rising sort read backwards, so ties keep their first order in both directions: NumPy's descending `argsort` gives `[8, 0, 3, 7, 2, 4, 5, 1, 6]` for the values in the tests.
- **`T: Num`**: numbers only for now, as NaN must be found and `f64` isn't `Ord`.
- **Lanes reuse the reductions' `lanes`**, so the axis checks, the views and the order of lanes are those already tested.

## TESTS

In `test/sort_test.la`, each expected result from NumPy (`stable=True`):

- [ ] A float row with NaNs, signed zeros, infinities and ties: `sort` and `argsort`, rising and falling.
- [ ] An integer matrix along axis 0, axis 1 and axis -1, both directions.
- [ ] A `[2, 3, 4]` array along its middle axis.
- [ ] Views: a transpose and a reversed slice sort as their copies do.
- [ ] Empty arrays and an axis of length 1.
- [ ] `AxisOutOfRange` for a 0-D array and for an axis past the end.
- [ ] Taking each lane's values at its `argsort` positions gives `sort`'s lane.

## ACCEPTANCE

- [ ] `sort` and `argsort` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
