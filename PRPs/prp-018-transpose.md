## FEATURE: Reorder an array's axes with `permute_dims`, and swap the last two with `matrix_transpose`

## OBJECTIVE

A caller reorders the axes of an array: the value at `[i, j, k]` moves to the position its axes now name. The common case, transposing a matrix or a stack of matrices, has its own name.

```lugha
let m = gw.from([2, 3], [0, 1, 2, 3, 4, 5])?;
gw.matrix_transpose(m)?        // array([[0, 3],
                               //        [1, 4],
                               //        [2, 5]])
let a = gw.reshape(gw.arange(0, 24, 1)?, [2, 3, 4])?;
gw.permute_dims(a, [2, 0, 1])?.shape()    // [4, 2, 3]: axis 2 first
gw.permute_dims(a, [-1, 0, 1])?.shape()   // [4, 2, 3]: -1 is the last axis
gw.matrix_transpose(a)?.shape()           // [2, 4, 3]: each 3×4 matrix transposed

gw.permute_dims(a, [0, 1])          // Err(WrongAxisCount([0, 1], [2, 3, 4]))
gw.permute_dims(a, [0, 1, 3])       // Err(AxisOutOfRange(3, [2, 3, 4]))
gw.permute_dims(a, [0, 0, 1])       // Err(RepeatedAxis([0, 0, 1], [2, 3, 4]))
gw.matrix_transpose(gw.arange(0, 3, 1)?)   // Err(TooFewAxes(2, [3]))
```

## CONTEXT

- Read first: `src/manip.la` (`normalize_axis`, `squeeze`), `src/error.la`, and the design's sections "Views" and "Names".
- Changes `src/manip.la`, `src/error.la`, `src/lib.la` and `test/error_test.la`; adds `test/transpose_test.la`.
- The design rules this builds:
  - **Names follow the array API standard**: `permute_dims`, `matrix_transpose`.
  - **Until views exist, every transpose copies values**, keeping row-major order.
  - **Axes may be negative, counting from the end.**
  - **A bad input is a value**: an error naming the axes and the shape.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `public fun permute_dims<T>(a: NdArray<T>, axes: i64[]): Result<NdArray<T>, ArrayError>`: axis `i` of the result is axis `axes[i]` of `a`, so the value at index `j` of the result is `a`'s value at the index whose entry `axes[i]` is `j[i]`.
- `public fun matrix_transpose<T>(a: NdArray<T>): Result<NdArray<T>, ArrayError>`: the last two axes swapped, the others left in place.
- Errors, checked in this order:
  - `axes` with a length other than `a.ndim()`: a new variant `WrongAxisCount(axes, shape)`, "axes [0, 1] must name each axis of shape [2, 3, 4] once".
  - An axis outside `-ndim .. ndim - 1`: `AxisOutOfRange(axis, shape)`, the first such.
  - Two entries naming one axis, after negatives are counted from the end: `RepeatedAxis(axes, shape)`.
  - `matrix_transpose` of an array with fewer than 2 axes: a new variant `TooFewAxes(needed, shape)`, "shape [3] has fewer than 2 axes".
- A 0-D array takes `permute_dims(a, [])` and gives itself.
- Export both functions; doc comments; add them to the changelog.

### Must NOT Do

- No views: both copy, as every reshape does until views exist.
- No `swapaxes` or `moveaxis`: NumPy's, not the array API's; `permute_dims` covers them.
- No `.T`-style accessor: glowworm's operations are free functions.

## DESIGN

`permute_dims` checks `axes`, then walks the result's positions in row-major order with an odometer over its shape, keeping an offset into `a`'s values: stepping result axis `i` moves the offset by `a`'s row-major stride of axis `axes[i]`. The values are read in that order and the result is made with `trusted`.

`matrix_transpose` builds the axes `[0, 1, …, n - 1, n - 2]` (the last two swapped) and calls `permute_dims`.

`TooFewAxes` holds the number of axes needed, so a later function needing a matrix (`matmul`) can use it.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5:

- **Negative axes are accepted**, as NumPy accepts them and as `squeeze` and `expand_dims` do.
- **Three errors, as NumPy raises them**: the wrong number of axes, an axis out of range, a repeated axis. `AxisOutOfRange` and `RepeatedAxis` already exist; the wrong count is new, since its fix is different.
- **`matrix_transpose` refuses fewer than 2 axes**, as NumPy and the array API do: a 1-D array is not a matrix, and transposing it as a no-op would hide a mistake.
- **Both live in `manip.la`**, beside `reshape` and `squeeze`: it grows to about 200 lines. The tests go in their own file, one per area, as reductions and comparisons have.

## TESTS

In `test/transpose_test.la`:

- [ ] `matrix_transpose` of a `[2, 3]` array gives the `[3, 2]` array worked out by hand.
- [ ] `permute_dims` of a `[2, 3, 4]` array by `[2, 0, 1]` has shape `[4, 2, 3]`, and three of its values, checked with `get`, are where the rule puts them.
- [ ] Negative axes give the same result as their positive counterparts.
- [ ] `matrix_transpose` of a `[2, 3, 4]` array transposes each matrix.
- [ ] Permuting by `[0, 1, 2]` gives the array unchanged; permuting twice by inverse axes gives it back.
- [ ] Each error: too few axes, too many, out of range both ways, repeated (also `[0, -3, 1]` for `[2, 3, 4]`), and `matrix_transpose` of a 0-D and a 1-D array.
- [ ] A 0-D array with `[]` gives itself; an array with a dimension of 0 keeps its values' count, 0, and gets the permuted shape.
- [ ] The original array is unchanged.

In `test/error_test.la`:

- [ ] `WrongAxisCount` and `TooFewAxes` print their messages.

## ACCEPTANCE

- [ ] Both functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
