## FEATURE: Make an array's fields private and read them through `shape()`, `ndim()` and `size()`

## OBJECTIVE

A caller reads an array's shape, rank and size through methods, and nothing outside `array.la` can build an `NdArray` or reach its fields, so every array has passed `from`'s checks.

```lugha
let a = gw.from([2, 3], [1, 2, 3, 4, 5, 6])?;
a.shape()   // [2, 3]
a.ndim()    // 2
a.size()    // 6

let z = gw.from([], [7])?;
z.shape()   // []
z.ndim()    // 0
z.size()    // 1

let e = gw.from([0, 4], empty)?;
e.ndim()    // 2
e.size()    // 0

let mut s = a.shape();
s[0] = 99;
a.shape()   // still [2, 3]: the caller's copy is its own

gw.NdArray { shape: [1], data: [5] }   // doesn't compile outside array.la (E0313)
```

## CONTEXT

- Read first: `src/array.la`, `src/lib.la`, `test/glowworm_test.la`, and the design's sections "What an array is" and "Names".
- Changes `src/array.la`; adds `test/accessor_test.la`.
- The design rules this builds:
  - **The fields are private.** Only `array.la` sees `shape` and `data`; other modules use accessors, so the check that a shape fits its values lives in one file.
  - **Cheap accessors are methods** (`shape()`, `ndim()`, `size()`), named as the array API standard names them.
  - **An array's shape always fits its values**, so `size()` can never disagree with the values held.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- Mark `shape` and `data` `private`.
- Add `public` methods on `NdArray<T>`, each with a doc comment:
  - `shape(self): i64[]`: the dimensions, one per axis.
  - `ndim(self): i64`: the number of axes; 0 for a 0-D array.
  - `size(self): i64`: the number of values; 1 for a 0-D array, 0 when any dimension is 0.
- Rename the module's private helper `size(shape)` to `count(shape)`, so it isn't read as the new method.
- Add the change to the changelog.

### Must NOT Do

- Don't add the package-only constructor the design describes. No module but `array.la` builds arrays yet; it comes with the first one that does (the fill creators), where a test can drive it.
- Don't change `from`'s errors or their messages: moving to `ArrayError` is its own PRP.
- Don't add `get`, `set` or a way to read the values: also their own PRP.

## DESIGN

`size()` returns `data.len`. Rule 1 makes that equal to the product of the dimensions, so it needs no second product and can't overflow. When views add strides and an offset over a shared buffer, the buffer can be larger than the array, and `size()` changes to the product of the shape; callers see no difference.

`shape()` returns the array's own `i64[]`. Lugha's arrays are copy-on-write values, so a caller that writes to what it got back copies it first and the array's shape never changes. That was checked by compiling and running the example above.

## CALLS MADE IN DISCOVERY

- **Methods, not free functions.** The design names cheap accessors as methods; `a.shape()` reads as the array API's `a.shape`. Alternative: `gw.shape(a)`.
- **`size()` reads `data.len` rather than recomputing the product.** It is cheaper and, by rule 1, equal. Alternative: call `count(shape)` and unwrap, which repeats a check `from` already made.
- **The package-only constructor waits** for the first module that needs it, so it lands with a test that uses it. Alternative: add it now, unused.
- **Rename the helper to `count`.** Lugha accepts a method and a module function both called `size` (checked by compiling), but a reader would have to stop and work out which is meant. Alternative: keep the name.
- **Tests in a new `test/accessor_test.la`**, one file per area. Alternative: add them to `test/glowworm_test.la`, which holds `from`'s tests.
- **No test that the fields can't be reached from outside.** It would be a test that doesn't compile, which `lughac test` reports as a failed file, not a passing test. Lugha's E0313 enforces it; the PRP checked it by hand.

## TESTS

In `test/accessor_test.la`:

- [ ] `shape()`, `ndim()` and `size()` of a `[2, 3]` array are `[2, 3]`, 2 and 6.
- [ ] A 0-D array (shape `[]`) has shape `[]`, `ndim()` 0 and `size()` 1.
- [ ] An array with a dimension of 0 (shape `[0, 4]`) has `ndim()` 2 and `size()` 0.
- [ ] Writing to the array returned by `shape()` leaves the array's shape unchanged.

## ACCEPTANCE

- [ ] `shape` and `data` are `private`; a literal `gw.NdArray { … }` outside `array.la` fails with E0313
- [ ] `shape()`, `ndim()` and `size()` behave as in the objective
- [ ] Every existing test still passes
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
