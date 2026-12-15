## FEATURE: Read part of an array with `slice`, one item per axis, by Python's rules

## OBJECTIVE

A caller reads part of an array, as `m[1:, ::2]` does in Python: a position on one axis, a stretch of another, every value of a third, a new axis of length 1, or one ellipsis standing for every axis not named. The result is a new array.

```lugha
let m = gw.reshape(gw.arange(0, 12, 1)?, [3, 4])?;   // [[0, 1, 2, 3], [4, 5, 6, 7], [8, 9, 10, 11]]

gw.slice(m, [gw.Slice.At(1)])?                           // m[1]       array([4, 5, 6, 7])
gw.slice(m, [gw.Slice.Range(1, i64.MAX, 1)])?            // m[1:]      rows 1 and 2
gw.slice(m, [gw.Slice.Range(-1, i64.MIN, -1)])?          // m[::-1]    rows reversed
gw.slice(m, [gw.Slice.At(-1), gw.Slice.Range(0, i64.MAX, 2)])?   // m[-1, ::2]  array([ 8, 10])
gw.slice(m, [gw.Slice.Ellipsis, gw.Slice.At(0)])?        // m[..., 0]  array([0, 4, 8])
gw.slice(m, [gw.Slice.NewAxis, gw.Slice.All, gw.Slice.At(1)])?.shape()   // m[None, :, 1]  [1, 3]
gw.slice(m, [gw.Slice.At(1), gw.Slice.At(2)])?           // m[1, 2]    array(6): a 0-D array
gw.slice(m, [gw.Slice.At(0), gw.Slice.Range(3, 1, 1)])?  // m[0, 3:1]  array([]): empty, as Python gives

gw.slice(m, [gw.Slice.At(3)])                      // Err(AtOutOfRange(3, 0, [3, 4]))
gw.slice(m, [gw.Slice.At(1), gw.Slice.At(2), gw.Slice.At(3)])   // Err(TooManyIndices(3, [3, 4]))
gw.slice(m, [gw.Slice.Ellipsis, gw.Slice.Ellipsis])             // Err(TwoEllipses)
gw.slice(m, [gw.Slice.Range(0, 3, 0)])                          // Err(ZeroStep(0, 3))
```

## CONTEXT

- Read first: `src/array.la` (`trusted`, `offset_of`), `src/manip.la` (`permute_dims`'s walk over an index), `src/error.la`, and the design's sections "Reading and slicing" and "Views".
- Adds `src/slicing.la` and `test/slicing_test.la`; changes `src/error.la`, `src/lib.la`, `test/error_test.la` and `docs/design.md`.
- The design rules this builds:
  - **`slice(a, [..])` takes one small value per axis**: one position (dropping the axis), a stretch, all of it, a new axis of length 1, and one ellipsis for every axis not named.
  - **Slices follow Python's rules**: stops exclusive, bounds outside the axis clipped to it, a negative step walking backwards. A step of 0 is an error.
  - **Until views exist, every slice copies values.**
  - **A bad input is a value**: a position out of range is an error, never a panic.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `public enum Slice`, `with Eq`, documented:
  - `At(i64)`: one position, a negative one counting from the end; the axis is dropped.
  - `Range(start: i64, stop: i64, step: i64)`: the positions from `start` towards `stop`, not including it, by `step`, as Python's `start:stop:step` gives them: negative bounds count from the end, bounds past either end are clipped, and a stretch that goes nowhere is empty.
  - `All`: every position of the axis, as `:` gives.
  - `NewAxis`: a new axis of length 1 at that place, as `None` gives.
  - `Ellipsis`: as many `All` as the axes not otherwise named, as `...` gives.
- `public fun slice<T>(a: NdArray<T>, items: Slice[]): Result<NdArray<T>, ArrayError>`, documented. Items name `a`'s axes from the first; axes left over are kept whole, as NumPy keeps them. `NewAxis` names none. The result's axes are, in order, one for each `Range` or `All` (and those `Ellipsis` stands for) and each `NewAxis`.
- Python's open bounds are written with the extremes, which clipping turns into the ends: `Range(1, i64.MAX, 1)` is `1:`, `Range(-1, i64.MIN, -1)` is `::-1`. Doc comments say so.
- Errors, checked before any value is read:
  - Two `Ellipsis`: a new variant `TwoEllipses`, "a slice can have only one ellipsis".
  - More `At`, `Range` and `All` items than `a` has axes: a new variant `TooManyIndices(count, shape)`, "3 indexes are too many for shape [3, 4]".
  - An `At` outside its axis: a new variant `AtOutOfRange(position, axis, shape)`, "index 3 is out of range for axis 0 of shape [3, 4]".
  - A `Range` with a step of 0: `ZeroStep(start, stop)`.
- Export `Slice` and `slice`; update the design; add them to the changelog.

### Must NOT Do

- **No writing into part of an array (`set_slice`)**: a later PRP, as the design plans.
- **No views**: the result copies, as every reshape does until views exist.
- **No fancy indexing** (lists of positions, `bool` masks): `where` covers masks for now; a later PRP when a use asks.
- No Python-style defaults (`Option` bounds): the extremes give every default exactly, by the clipping rule Python itself applies.

## DESIGN

`slice` first expands the items: it finds the one `Ellipsis`, counts the items that name an axis, and replaces the `Ellipsis` with that many `All` that the count falls short of `a.ndim()`, then pads the end with `All`. Then it walks the expanded items with an axis counter, building for each of `a`'s axes the list of positions to read (one for `At`, the stretch for `Range` and `All`) and the result's shape (`NewAxis` adds a 1 that reads nothing).

A `Range`'s positions follow CPython's `slice.indices`: a negative bound has the axis length added; then, for a positive step, bounds are clipped to `0 ..= length`; for a negative step, to `-1 ..= length - 1`. The length of the stretch is worked out without overflow: the bounds are already within the axis before any arithmetic on them, and adding the length to `i64.MIN` can't overflow.

The values are read with an odometer over the position lists, last axis fastest, summing each axis's position times its row-major stride. The result is made with `trusted`: its size is the product of the list lengths, never more than `a`'s.

## CALLS MADE IN DISCOVERY

- **The items are an enum, `Slice`, not the functions `at()`, `range()`, `all()`, `new_axis()` and `ellipsis()` the design sketched.** `all` is already the reduction `gw.all`, and Lugha has no overloading; a function named `range` would also hide Lugha's own `range` in glowworm's modules. An enum keeps the design's names as its variants, and a caller can build lists of items. The design changes to say so. Lugha builds a variant with the enum's name, so items read `gw.Slice.At(1)`.
- **Open bounds are the extremes**, `i64.MAX` and `i64.MIN`, not `Option`s: Python's clipping makes them mean exactly "to the end", checked in NumPy (`m[0, i64.MAX:i64.MIN:-1]` is the whole row reversed).
- **Selecting every axis with `At` gives a 0-D array**, not a plain value: `slice` always gives an array; `get` gives a value.
- **Axes not named are kept whole**, as NumPy does (`m[1]` is row 1).
- **Three new errors**, as NumPy raises them: a position out of range, too many indexes, two ellipses. The position error holds the axis, as NumPy's message does, since `IndexOutOfRange` holds a full index.
- **A new module, `slicing.la`**, with the tests in `test/slicing_test.la`.

## TESTS

In `test/slicing_test.la`, each checked against NumPy's result on `m`, a `[3, 4]` array counting from 0:

- [ ] `At` on the first axis, and a negative `At`.
- [ ] `Range` forward, backward with a negative step, with a step of 2, with bounds past both ends, with the extremes as open bounds, and one that goes nowhere (`3:1`).
- [ ] `All` and leaving axes off give the same.
- [ ] `Ellipsis` at the start, the end and the middle of a 3-D array, and alone.
- [ ] `NewAxis` at the start, between and at the end; on a 0-D array.
- [ ] `At` on every axis gives a 0-D array; no items give a copy of the array.
- [ ] Each error: `At` out of range both ways, too many indexes, two ellipses, a step of 0.
- [ ] A slice of an array with a dimension of 0, and a `Range` over an axis of length 0.
- [ ] The original is unchanged.

In `test/error_test.la`:

- [ ] `TwoEllipses`, `TooManyIndices` and `AtOutOfRange` print their messages.

## ACCEPTANCE

- [ ] `slice` behaves as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
