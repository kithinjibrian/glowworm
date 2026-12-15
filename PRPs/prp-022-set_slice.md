## FEATURE: Write values into the part of an array a slice names, with `set_slice`

## OBJECTIVE

A caller writes into part of an array, as `m[1:, ::2] = v` does in Python: the items name the part as `slice` reads it, and the values are broadcast to its shape. The array is changed in place, as `set` changes one value.

```lugha
let mut m = gw.reshape(gw.arange(0, 12, 1)?, [3, 4])?;
m.set_slice([gw.Slice.At(0)], gw.full([], -1)?)?;
// m is [[-1, -1, -1, -1], [4, 5, 6, 7], [8, 9, 10, 11]]: one value, broadcast to the row

m.set_slice([gw.Slice.All, gw.Slice.At(-1)], gw.from([3], [100, 200, 300])?)?;
// the last column is now 100, 200, 300

m.set_slice([gw.Slice.Range(1, i64.MAX, 1), gw.Slice.Range(0, 2, 1)], gw.from([2], [7, 8])?)?;
// rows 1 and 2 start with 7, 8: a row broadcast down the part

m.set_slice([gw.Slice.All, gw.Slice.At(0)], gw.from([2], [1, 2])?)
// Err(CantBroadcastTo([2], [3])), and m is unchanged
m.set_slice([gw.Slice.At(3)], gw.full([], 0)?)
// Err(AtOutOfRange(3, 0, [3, 4])), as slice gives
```

## CONTEXT

- Read first: `src/array.la` (`set`), `src/slicing.la`, `src/broadcast.la` (`broadcast_to`), and the design's sections "Reading and slicing" and "Views".
- Changes `src/array.la`, `src/slicing.la` and `docs/design.md`; adds `test/set_slice_test.la`.
- The design rules this builds:
  - **Writing into part of an array is an explicit `set_slice`.**
  - **A write never reaches another array**: copies taken earlier keep their values, as with `set`.
  - **Slices follow Python's rules**, the same items as `slice`.
  - **A bad input is a value**: on an error the array is unchanged.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- On `NdArray<T>`, `public fun set_slice(mut self, items: Slice[], values: NdArray<T>): Result<(), ArrayError>`: the positions `slice(self, items)` would read are written with `values`, broadcast one way to the shape `slice` would give, in the same order.
- Every error is found before anything is written, so on an error the array is unchanged:
  - The items' errors, as `slice` gives them: `TwoEllipses`, `TooManyIndices`, `AtOutOfRange`, `ZeroStep`.
  - Values that can't be broadcast to the part's shape: `CantBroadcastTo(values' shape, part's shape)`.
- Writing reads `values` as they were when called, even when they are a copy of the array still sharing its values. (`m.set_slice(items, m)` itself doesn't compile: Lugha refuses passing an array to a `mut self` method called on it.)
- Copies of the array taken before the call keep their values.
- Doc comment; add it to the changelog; update the design.

### Must NOT Do

- **Not a free function returning a new array**: see the calls below.
- No writing through lists of positions or masks: as for `slice`, later.
- No views: nothing changes about how `slice` reads.

## DESIGN

`slicing.la`'s work is split: a package function, `selection(shape, items)`, gives the part's shape and the offset in the array's values of each position it names, in row-major order, or the items' error. `slice` reads the values at those offsets; `set_slice` writes them. `set_slice` broadcasts `values` to the part's shape with `broadcast_to`, which gives `CantBroadcastTo` and a list of values in the same order as the offsets, then writes each into `self`'s values.

`set_slice` is a method on `NdArray`, so it lives in `array.la`, which imports `selection` from `slicing.la` while `slicing.la` imports `array.la`: Lugha allows the two modules to import each other, which a scratch package confirmed.

`values` is a separate array value, so if it is a copy sharing `self`'s values, the first write copies `self`'s, and `values` keeps reading the old ones, as NumPy's overlapping assignment behaves.

## CALLS MADE IN DISCOVERY

- **A method writing in place, like `set`, not a free function returning a new array.** A scratch run showed that a free function copies the whole array on every call, even written `a = f(a, …)`: two writes into a 100,000-value array copied 200,000 values. A `mut self` method writes in place, as `set` does with no copy. The design's rule that operations are free functions keeps its exception for writes, which `set` already is.
- **Values broadcast one way to the part's shape**, as NumPy's `a[...] = v` does: a single value is a 0-D array, `gw.full([], v)?`.
- **The errors come from `slice` and `broadcast_to`**: no new variants.
- **Everything is checked before the first write**, as `set` does, so a failed call changes nothing.

## TESTS

In `test/set_slice_test.la`:

- [ ] A 0-D value broadcast to a row; a 1-D value to a column; a row broadcast down a 2-D part, each checked by printing the array.
- [ ] A reversed `Range` writes in reversed order; `Ellipsis` and `NewAxis` name the part as `slice` does.
- [ ] Writing every value (`[]` items) with an array of the same shape replaces them all.
- [ ] An empty part writes nothing and succeeds.
- [ ] Each error leaves the array unchanged: values that don't broadcast, `At` out of range, too many indexes, two ellipses, a step of 0.
- [ ] With `let same = m;`, `m.set_slice([Range(-1, i64.MIN, -1)], same)` reverses the rows, reading the old values.
- [ ] A copy taken before keeps its values.
- [ ] After the change, `slice` gives the same results as before, its tests passing unchanged.

## ACCEPTANCE

- [ ] `set_slice` behaves as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
