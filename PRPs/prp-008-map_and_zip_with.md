## FEATURE: Apply a function to every value of an array with `map`, or to matching values of two same-shape arrays with `zip_with`

## OBJECTIVE

A caller computes a new array from one or two arrays by giving the function to apply to each value. The result has the same shape, and its element type is whatever the function returns.

```lugha
let a = gw.reshape(gw.arange(1, 7, 1)?, [2, 3])?;   // [[1, 2, 3], [4, 5, 6]]
let k = 10;
gw.map(a, fun(x) = x * k)              // array([[10, 20, 30],
                                       //        [40, 50, 60]])
gw.map(a, fun(x) = x > 3)              // array([[false, false, false],
                                       //        [ true,  true,  true]])
gw.map(a, fun(x: i64): f64 = x.round<f64>() / 2.0)   // i64 to f64

let b = gw.full([2, 3], 100)?;
gw.zip_with(a, b, fun(x, y) = x + y)?  // array([[101, 102, 103],
                                       //        [104, 105, 106]])
gw.zip_with(a, gw.zeros<i64>([3, 2])?, fun(x, y) = x + y)
                                       // Err(ShapeMismatch([2, 3], [3, 2]))
```

## CONTEXT

- Read first: `src/array.la`, `src/manip.la`, `src/error.la`, and the design's sections "Element types" and "Arithmetic".
- Adds `src/elementwise.la` and `test/elementwise_test.la`; changes `src/error.la`, `src/lib.la` and `test/error_test.la`.
- The design rules this builds:
  - **Converting between element types is an explicit `map`.** There is no promotion between types.
  - **A bad input is a value, not a crash**: two arrays of different shapes give an error.
  - **Values are stored flat in row-major order**, so values at the same index of two same-shape arrays sit at the same flat position.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `public fun map<T, U>(a: NdArray<T>, f: fun(T): U): NdArray<U>`: `a`'s shape, with `f` of each value. Can't fail, so it returns the array.
- `public fun zip_with<T, U, V>(a: NdArray<T>, b: NdArray<U>, f: fun(T, U): V): Result<NdArray<V>, ArrayError>`: `f` of the values at each index of `a` and `b`, which must have the same shape.
- A new variant `ShapeMismatch(i64[], i64[])`, holding both shapes: `"shapes [2, 3] and [3, 2] don't match"`.
- The value at each index of the result is `f` of the value (or values) at that index.
- Export both functions; doc comments on them and the variant; add them to the changelog.

### Must NOT Do

- Don't broadcast in `zip_with`: shapes must be equal. Broadcasting is the next PRP; it will make some shapes that are refused today work, which breaks no caller.
- Don't add arithmetic (`add`, `multiply` …): it comes with broadcasting and `Scalar`'s checked operations.
- Don't add `map_inplace` or other in-place forms: the design puts them after v1.

## DESIGN

Both go in `src/elementwise.la`, the home the design's later elementwise functions (arithmetic, comparisons, `where`) will share.

`map` is `trusted(a.shape(), a.values().map(f))`: Lugha's array `map` builds the new values in one allocation. `zip_with` checks the shapes, then pairs the two value lists position by position (`iter().zip(…).map(…).collect()`). Both shapes are equal, so the flat positions line up, and the result has `a`'s shape. All of this, including closures capturing a value, a function changing the element type, and empty arrays, was checked by compiling a scratch program.

## CALLS MADE IN DISCOVERY

- **The names are `map` and `zip_with`**: the array API has no general-purpose elementwise function, and these are the names Rust ndarray, Nx and functional languages use. Alternative: NumPy's `vectorize`, which names a different idea (wrapping a function, not applying it).
- **Free functions taking the array first**, like the rest of glowworm, not methods.
- **`map` returns the array, `zip_with` a `Result`**: only `zip_with` can be given a bad input.
- **`ShapeMismatch` is named for what's wrong, not for broadcasting.** Once broadcasting arrives, the same variant will cover shapes that can't be broadcast, with the message changed to say so; callers matching on it won't break.
- **The result takes `a`'s shape**: with equal shapes, `a`'s and `b`'s are the same.
- **The order `f` is called in isn't promised.** A Lugha closure can't change what it captured, so the order can't be seen; leaving it open lets a later fast path walk values in memory order.
- **`f` may not fail.** A function returning a `Result` gives an array of `Result`s, which the caller can inspect; a `try_map` that stops at the first error can come when a use asks.

## TESTS

In `test/elementwise_test.la`:

- [ ] `map` of a `[2, 3]` array with a closure that captures a value.
- [ ] `map` to `bool` and to `f64`: the element type changes.
- [ ] `map` of a 0-D and of an empty (`[0, 4]`) array keeps the shape.
- [ ] `map` leaves the original unchanged.
- [ ] `map` keeps each result at its value's index: `get` on the result at several indexes gives `f` of `get` on the original there.
- [ ] `zip_with` of two `[2, 3]` arrays, adding them.
- [ ] `zip_with` of arrays of different element types (`i64` and `f64`) to a third type (`string`).
- [ ] `zip_with` of two 0-D and of two empty arrays.
- [ ] `zip_with` refuses `[2, 3]` with `[3, 2]` and with `[6]`: the same size isn't enough.

In `test/error_test.la`:

- [ ] `ShapeMismatch` prints its message.

## ACCEPTANCE

- [ ] `map` and `zip_with` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
