## FEATURE: Join arrays along an existing axis with `concat`, or a new one with `stack`

## OBJECTIVE

A caller joins several arrays into one: end to end along an axis they already have, or side by side along a new axis.

```lugha
let a = gw.from([2, 3], [0, 1, 2, 3, 4, 5])?;
let b = gw.from([2, 3], [6, 7, 8, 9, 10, 11])?;
let c = gw.from([2, 2], [0, 1, 2, 3])?;

gw.concat([a, b], 0)?       // shape [4, 3]: b's rows after a's
gw.concat([a, c], 1)?       // array([[0, 1, 2, 0, 1],
                            //        [3, 4, 5, 2, 3]])
gw.concat([a, c], -1)?      // the same: -1 is the last axis

gw.stack([a, b], 0)?        // shape [2, 2, 3]: a and b as two layers
gw.stack([a, b], -1)?       // shape [2, 3, 2]: array([[[ 0,  6], [ 1,  7], …

gw.concat([a, c], 0)        // Err(CantJoin([2, 3], [2, 2]))
gw.stack([a, c], 0)         // Err(CantJoin([2, 3], [2, 2]))
gw.concat(none, 0)          // Err(NoArrays): an empty list
gw.concat([gw.full([], 1)?, gw.full([], 2)?], 0)   // Err(TooFewAxes(1, [])): 0-D can't be joined end to end
```

## CONTEXT

- Read first: `src/manip.la` (`normalize_axis`, `expand_dims`), `src/array.la` (`check_shape`, `trusted`), `src/error.la`, and the design's section "Names".
- Adds `src/join.la` and `test/join_test.la`; changes `src/error.la`, `src/lib.la` and `test/error_test.la`.
- The design rules this builds:
  - **Names follow the array API standard**: `concat`, `stack`.
  - **Axes may be negative, counting from the end.**
  - **An array's shape always fits its values**, checked wherever an array is made.
  - **A bad input is a value**: an error naming the shapes.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `public fun concat<T>(arrays: NdArray<T>[], axis: i64): Result<NdArray<T>, ArrayError>`: the arrays end to end along `axis`, in the order given. Every array has the same number of axes, and the same length on every axis but `axis`; the result's length there is the sum of theirs.
- `public fun stack<T>(arrays: NdArray<T>[], axis: i64): Result<NdArray<T>, ArrayError>`: the arrays, all the same shape, side by side along a new axis at position `axis` of the result, whose length is the number of arrays. `axis` runs from `-(ndim + 1)` to `ndim`, as for `expand_dims`.
- Errors:
  - An empty list: a new variant `NoArrays`, "there are no arrays to join".
  - `concat` of 0-D arrays: `TooFewAxes(1, shape)`.
  - An axis out of range: `AxisOutOfRange(axis, shape)`, holding the first array's shape.
  - An array that doesn't fit the first, by number of axes or by a length: a new variant `CantJoin(first, other)` holding both shapes, the first such array's.
  - A joined length that doesn't fit an `i64`: `ShapeTooLarge` holding the shape of the array whose length took the sum past it; a result whose size doesn't fit: `ShapeTooLarge` holding the result's shape.
- A list of one array gives a copy of it (`stack` with the new axis).
- Export both; doc comments; add them to the changelog.

### Must NOT Do

- No `axis` absent to mean "flatten first", which the array API allows for `concat`: Lugha has no default arguments; `flatten` each first.
- No `hstack`, `vstack` or `dstack`: NumPy's, not the array API's.
- No type promotion: the arrays share one element type.

## DESIGN

`concat` checks the list, the axis and each shape, then works out the result's shape with a checked sum along the axis and passes it through `check_shape`. In row-major order, each array's values are `outer` runs, `outer` being the product of the lengths before the axis, of `length × inner` values; the result is those runs interleaved: for each of the `outer` blocks, each array's run in turn.

`stack` checks that every shape equals the first, then gives each array a length-1 axis at `axis` with `expand_dims` and calls `concat` along it. The shapes are checked first so the error names the arrays' own shapes, not the expanded ones.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5:

- **The errors NumPy raises**: an empty list, 0-D arrays in `concat`, an axis out of range, a mismatched shape. `NoArrays` and `CantJoin` are new; 0-D reuses `TooFewAxes`, which was made to be reused, and the axis reuses `AxisOutOfRange`.
- **One `CantJoin` for both functions and both mismatches** (number of axes, or a length), holding the first shape and the first that didn't fit: the caller knows which function and axis they asked for, and the two shapes show what differs.
- **`stack` of 0-D arrays is allowed**, giving a 1-D array, as NumPy gives.
- **A joined length that overflows is `ShapeTooLarge`**: arrays whose other lengths include 0 hold no values, so their lengths along the axis can be anything, and their sum must be checked.
- **A new module, `join.la`**, as `manip.la` is past 200 lines and joining takes several arrays where its functions take one.

## TESTS

In `test/join_test.la`:

- [ ] `concat` along axis 0 and axis 1 of `[2, 3]` and `[2, 2]` arrays, worked out by hand; a negative axis gives the same.
- [ ] `concat` of three 1-D arrays, and of a list of one.
- [ ] `concat` with an array of length 0 along the axis leaves the others' values.
- [ ] `stack` along axis 0, 1, 2 and -1 of two `[2, 3]` arrays, with values checked; `stack` of 0-D arrays gives a 1-D array.
- [ ] Each error: an empty list for both, 0-D in `concat`, the axis out of range both ways for both (`stack` of `[2, 3]` arrays refuses 3 and -4), a differing number of axes, a differing length, `stack` of differing shapes.
- [ ] Two `[0, i64.MAX]` arrays joined along axis 1 are `ShapeTooLarge`.
- [ ] The originals are unchanged.

In `test/error_test.la`:

- [ ] `NoArrays` and `CantJoin` print their messages.

## ACCEPTANCE

- [ ] Both functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
