## FEATURE: Compare arrays value by value into `bool` arrays, combine them with `logical_*`, and pick values with `where`

## OBJECTIVE

A caller compares two arrays, broadcasting, and gets an array of `bool`; combines such arrays with and, or, xor and not; and uses one to choose, value by value, between two other arrays.

```lugha
let a = gw.from([4], [1, 5, 3, 7])?;
let b = gw.from([4], [4, 5, 6, 7])?;
gw.less(a, b)?                     // array([ true, false,  true, false])
gw.equal(a, b)?                    // array([false,  true, false,  true])
gw.greater_equal(a, gw.full([], 4)?)?   // broadcasting: array([false,  true, false,  true])

let nan = gw.from([2], [0.0 / 0.0, 1.0])?;
gw.equal(nan, nan)?                // array([false,  true]): NaN equals nothing
gw.not_equal(nan, nan)?            // array([ true, false])

let small = gw.less(a, b)?;
let odd = gw.map(a, fun(x) = x % 2 == 1);
gw.logical_and(small, odd)?        // array([ true, false,  true, false])
gw.logical_not(small)              // array([false,  true, false,  true]), no Result

gw.where(small, a, b)?             // array([1, 5, 3, 7]): a where small, else b
gw.where(small, a, gw.full([], 0)?)?    // array([1, 0, 3, 0])
gw.less(a, gw.zeros<i64>([3])?)    // Err(ShapeMismatch([4], [3]))
```

## CONTEXT

- Read first: `src/elementwise.la`, `src/broadcast.la`, `src/arith.la`, and the design's sections "Element types", "Arithmetic" and "Names".
- Adds `src/compare.la` and `test/compare_test.la`; changes `src/lib.la`.
- The design rules this builds:
  - **Comparisons return bool arrays**, which generic element types give at no extra cost.
  - **Arrays of different shapes are combined by broadcasting**, with shapes that can't be broadcast an error naming both.
  - **Names follow the array API standard**: `equal`, `not_equal`, `less`, `less_equal`, `greater`, `greater_equal`, `logical_and`, `logical_or`, `logical_xor`, `logical_not`, `where`.
  - **Floats aren't checked**: comparisons involving NaN follow IEEE 754.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- In `src/compare.la`, each `public`, documented and broadcasting, returning `Result<NdArray<bool>, ArrayError>`:
  - `equal<T: Eq>(a, b)` and `not_equal<T: Eq>(a, b)`.
  - `less<T: Num>(a, b)`, `less_equal`, `greater` and `greater_equal`.
  - `logical_and(a, b)`, `logical_or(a, b)` and `logical_xor(a, b)` on `NdArray<bool>`.
- `logical_not(a: NdArray<bool>): NdArray<bool>`: can't fail, so no `Result`.
- `where<T>(condition: NdArray<bool>, x1: NdArray<T>, x2: NdArray<T>): Result<NdArray<T>, ArrayError>`: at each index, `x1`'s value where `condition` is true and `x2`'s where false, with all three shapes broadcast together.
- NaN follows IEEE 754: `equal` is false and `not_equal` true when either side is NaN; every ordering comparison with NaN is false.
- Shapes that can't be broadcast are `ShapeMismatch`, as from `broadcast_shapes`.
- Export the twelve functions; add them to the changelog.

### Must NOT Do

- No `maximum`, `minimum` or `clip`: the next PRP, with their NaN rules.
- No `any` and `all`: they are reductions, which come with reductions.
- No ordering of strings or of callers' own types: see the calls below.

## DESIGN

Every two-array function is `zip_with` with Lugha's own operator, so broadcasting and its errors come from there.

`where` broadcasts three arrays, which `zip_with` doesn't: it takes `broadcast_shapes([condition, x1, x2])`, reads each array through `broadcast_positions`, and picks each value. `broadcast_positions` is package-visible already.

A scratch program confirmed the Lugha facts this relies on: `i64`, `f64`, `bool` and `string` all satisfy `Eq`, with NaN unequal to itself; `f64` doesn't satisfy `Ord` (E0451, "floats have `<` but no order of their own"); a `Num` bound gives `<` on both `i64` and `f64`, false whenever NaN is involved; and `where` is not a reserved word.

## CALLS MADE IN DISCOVERY

- **Ordering comparisons take `T: Num`.** Lugha's `Ord` leaves out floats, which the array API's comparisons are mostly for, while `Num` covers every built-in number type with IEEE 754's NaN rules. Strings and callers' own types can't be ordered this way; the array API defines comparisons only for numbers. Alternative: a glowworm ordering interface, when a use asks.
- **`equal` takes `T: Eq`**, so `bool`, `string` and callers' own types with `with Eq` compare too, as the array API's `equal` allows any type.
- **`logical_not` returns the array**: one array, so no shape can be wrong.
- **`where` takes `x1` and `x2` of the same element type**: glowworm doesn't promote types.
- **`compare.la` is a new module**, so `elementwise.la` stays the general machinery and each family of functions has its own file.

## TESTS

In `test/compare_test.la`:

- [ ] Each of the six comparisons on two `[4]` `i64` arrays, giving the expected `bool` array.
- [ ] The comparisons on `f64`, and with NaN on either side: `equal` false, `not_equal` true, each ordering false.
- [ ] `equal` on `bool` and on `string` arrays.
- [ ] Comparisons broadcast a 0-D array against a `[4]` one, and a `[2, 1]` column against a `[3]` row.
- [ ] Comparisons refuse shapes that don't broadcast.
- [ ] `logical_and`, `logical_or` and `logical_xor` over all four pairs of `true` and `false`, and broadcasting.
- [ ] `logical_not` flips every value, keeping a 2-D shape.
- [ ] `where` with three same-shape arrays, with a 0-D `x2`, with a 0-D condition, and with all three broadcast (`[2, 1]` condition, `[3]` `x1`, 0-D `x2`, giving `[2, 3]`).
- [ ] `where` refuses shapes that don't broadcast, naming the shape so far and the one that didn't fit.
- [ ] Empty and 0-D arrays keep their shapes through each function.

## ACCEPTANCE

- [ ] The twelve functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
