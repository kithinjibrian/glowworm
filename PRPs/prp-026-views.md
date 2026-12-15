## FEATURE: Views, part 1: arrays read through strides and an offset, so slicing and reordering axes copy nothing

## OBJECTIVE

`slice`, `permute_dims`, `matrix_transpose`, `expand_dims` and `squeeze` give back an array that shares the original's values instead of copying them: making one costs only its shape, however large the array. Nothing a caller sees changes: every result has the same values as before, and a write to either array never reaches the other.

```lugha
let big = gw.zeros<f64>([1000, 1000])?;          // a million values
let row = gw.slice(big, [gw.Slice.At(3)])?;       // shares big's values: nothing copied
let t = gw.matrix_transpose(big)?;                // shares them too
t.get([5, 3])?                                    // read through the strides: no copy

let mut part = gw.slice(big, [gw.Slice.Range(0, 2, 1)])?;
part.set([0, 0], 7.0)?;                           // part gets its own 2000 values first;
big.get([0, 0])?                                  // 0.0: big is untouched
```

The second part, `reshape`, `flatten` and `broadcast_to` as views, is its own PRP.

## CONTEXT

- Read first: `src/array.la`, `src/slicing.la` (`selection`), `src/manip.la` (`permute_dims`, `expand_dims`, `squeeze`), and the design's section "Views".
- Changes `src/array.la`, `src/slicing.la`, `src/manip.la`, `docs/design.md` and `TODO.md`; adds `test/view_test.la`.
- The design rules this builds:
  - **Views add `strides` and `offset` to an array**, counted in elements and signed, over a shared buffer: the value at `[i0, …, in]` is at `offset + Σ i_k · strides_k`. Logical order stays row-major whatever the strides.
  - **The lowest and highest positions an array can reach lie inside its buffer**, checked where an array is made.
  - **Whether an array is contiguous is worked out, never stored.**
  - **A write never reaches the array a view was taken from**; there is one array type.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `NdArray` holds `strides: i64[]` and `offset: i64` beside its shape and buffer, all private. Every array made today (by `from`, the creators, and every operation through `trusted`) has the standard layout: offset 0, row-major strides, a buffer of exactly its values.
- A package function makes a view: a buffer, shape, strides and offset, checking that every position the view can reach lies inside the buffer; a failed check is a glowworm bug, so it panics with the layout, never on a caller's input.
- `values()`, which every other module reads through, gives the values in row-major order: the buffer itself for the standard layout, else gathered through the strides.
- `size()` is the product of the shape; `get` reads through the strides; printing reads `values()`.
- **Writes:** `set` and `set_slice` on an array without the standard layout first give it its own buffer of its values, in the standard layout, then write in place. On the standard layout they write in place as now, Lugha's copy-on-write keeping other arrays' values.
- These return views, sharing the buffer:
  - `slice`: each `At` adds its position times the stride to the offset and drops the axis; each `Range` multiplies the stride by its step and starts at its first position; `All` keeps the axis; `NewAxis` adds a length-1 axis with stride 0.
  - `permute_dims` and `matrix_transpose`: the strides reordered with the shape.
  - `expand_dims`: a length-1 axis with stride 0; `squeeze`: length-1 axes dropped with their strides.
- Every existing test passes unchanged.
- Update the design and the changelog; add the second part to `TODO.md`.

### Must NOT Do

- **No `reshape`, `flatten` or `broadcast_to` views**: part 2. A reshape of a view needs the copy-or-view rule, and a zero stride from broadcasting needs the write rule tested on repeated values.
- **No operation reads through strides directly**: they read `values()`, which gathers once for a view. Elementwise and reduction loops over strides are a later optimisation, if a use needs it.
- No public strides, offset or "is this a view": the layout stays private, as the shape is behind `shape()`.

## DESIGN

**Layout.** `strides` and `offset` join `shape` and `data` (the buffer). `standard(shape)` gives row-major strides. The standard layout is the one `trusted` and `from` make; `is_standard(self)` checks offset 0, the strides `standard(shape)` gives (ignoring axes of length 1, whose stride never matters), and a buffer of exactly `size()` values. `values()` returns `self.data` when standard, else walks the index in row-major order with an odometer, adding each stride, as `permute_dims` does now.

**Views.** `view(data, shape, strides, offset)` checks, for a non-empty shape, that `offset + Σ min(0, (n_k − 1) · s_k) ≥ 0` and `offset + Σ max(0, (n_k − 1) · s_k) < data.len`. `slice` builds the view's shape, strides and offset from the expanded items instead of a list of offsets; `set_slice` keeps using `selection`, after making the array standard. `permute_dims`, `expand_dims` and `squeeze` move strides with their axes.

**Writes.** Lugha copies a shared buffer whole on its first write. A small view of a large buffer would copy all of it, and a view with a negative or zero stride can't be written through in place by one offset rule, so a write to a non-standard array first gathers its values into a buffer of its own (`self.data = self.values()`, standard strides, offset 0): a cost of the view's size, once, after which writes are in place.

## CALLS MADE IN DISCOVERY

- **Two parts, this one first**: storage plus the functions whose results are always views. Reshapes (view only when the strides allow it) and broadcasts (zero strides, many indexes on one value) each add a rule; they come next, with their own tests.
- **Other modules don't change**: all of them read through `values()` and build through `trusted`, so the layout stays inside `array.la` and the three modules that make views.
- **A write makes the array standard first**, instead of relying on Lugha's whole-buffer copy, so writing into a small slice of a big array costs the slice's size, not the array's, and a negative stride is written through the same way as any other.
- **No way to tell from outside that an array is a view**: tests check what callers see (values, shapes, writes not leaking), and the saving is measured at hand-over with `LUGHA_COPY_REPORT`.
- **The view check panics**: only glowworm's own code makes views, so a view outside its buffer is a bug in glowworm, which the rule "a bad input is a value" doesn't cover; every view a test makes passes through it.

## TESTS

In `test/view_test.la`:

- [ ] A slice, a transpose, `expand_dims` and `squeeze` of an array give the same values and shape as before, printed.
- [ ] Chains of views: a slice of a transpose of a slice, a reversed range of a transposed array, a `NewAxis` then `squeeze`: values checked against NumPy.
- [ ] `get` on views of each kind, with negative indexes.
- [ ] Writing into a view with `set` and `set_slice` leaves the original unchanged; writing into the original leaves an earlier view unchanged.
- [ ] Writing through a reversed view and a transposed view puts values where the view's index says.
- [ ] Operators, `map`, `add`, `sum`, `sum_axis`, `matmul`, `concat` and printing work on views as on copies.
- [ ] Empty views (a range that goes nowhere, an axis of 0) and 0-D views (`At` on every axis).
- [ ] Every existing test passes unchanged.

## ACCEPTANCE

- [ ] The five functions return views, and callers see no change
- [ ] A copy report shows `slice` and `matrix_transpose` of a large array copying nothing
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
