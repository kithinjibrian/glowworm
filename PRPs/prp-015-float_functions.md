## FEATURE: Square roots, exponentials, logarithms and rounding of float arrays

## OBJECTIVE

A caller applies `sqrt`, `exp`, `log`, `floor` and `ceil` to every value of a float array, keeping its shape. Values outside a function's domain give NaN or infinity, as IEEE 754 and NumPy give them, so none can fail.

```lugha
let x = gw.from([4], [4.0, 2.0, 0.0, -1.0])?;
gw.sqrt(x)        // array([2.0, 1.4142135623730951, 0.0, NaN])
gw.exp(x)         // array([54.598150033144236, 7.38905609893065, 1.0, 0.36787944117144233])
gw.log(x)         // array([1.3862943611198906, 0.6931471805599453, -inf, NaN])

let y = gw.from([4], [-0.5, 2.5, -1.5, 3.0])?;
gw.floor(y)       // array([-1.0, 2.0, -2.0, 3.0])
gw.ceil(y)        // array([-0.0, 3.0, -1.0, 3.0])

gw.sqrt(gw.arange(0, 4, 1)?)   // doesn't compile: integers aren't Float
```

## CONTEXT

- Read first: `src/scalar.la`, `src/elementwise.la`, `src/arith.la`, and the design's sections "Element types" and "Names".
- Adds `src/math.la` and `test/math_test.la`; changes `src/scalar.la`, `src/lib.la` and `docs/design.md`.
- The design rules this builds:
  - **Names follow the array API standard**: `sqrt`, `exp`, `log` (the natural logarithm), `floor`, `ceil`.
  - **Floats aren't checked**: values outside a function's domain follow IEEE 754.
  - **Operations touch nothing outside themselves**: `std.math` needs no capability.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `Float` declares `sqrt`, `exp`, `log`, `floor` and `ceil`, each `(self): Self`; the `f64` impl calls `std.math`'s `sqrt`, `exp`, `ln`, `floor` and `ceil`.
- In `src/math.la`, for `T: Float`, each `public` and documented: `sqrt(a)`, `exp(a)`, `log(a)`, `floor(a)` and `ceil(a)`, returning `NdArray<T>` with `a`'s shape and the function applied to each value. They can't fail, so no `Result`.
- Edge values as IEEE 754 and NumPy give them: `sqrt` of a negative is NaN and of `-0.0` is `-0.0`; `log` of `0.0` is `-inf` and of a negative NaN; `exp` too large is `inf`; `floor` and `ceil` keep `inf`, `-inf` and the sign of zero, so `ceil(-0.5)` is `-0.0`; NaN gives NaN everywhere.
- Export the five functions; update the design's `Float` line; add them to the changelog.

### Must NOT Do

- No integer `floor` and `ceil`, though the array API gives integers back unchanged: on an integer they do nothing, and only floats need them.
- No `round`, `trunc`, `abs`, `pow`, `log10` or trigonometry: later PRPs, as uses ask. Each is one `Float` method and one function.
- No float `floor_divide`: with `floor` in place it is `floor(divide(a, b))`, its own PRP.

## DESIGN

`std.math`'s functions take a concrete `f64`, so a generic `T: Float` can't call them. `Float` declares the five as methods, and each array function is `map(a, fun(x) = x.sqrt())` and so on. The functions live in their own module, `math.la`, beside `arith.la` and `compare.la`.

A scratch program built this way gave, for `4.0, 2.0, 0.0, -0.0, -1.0, inf, -inf, NaN, 1000.0, -0.5, 2.5`, exactly NumPy 2.5.5's values for all five functions, signs of zero included.

## CALLS MADE IN DISCOVERY

- **`Float` gains the five methods, so a caller's own `Float` type must add them**, as `Scalar` gained `checked_neg`. `Float` has been an empty marker; it now says what a float can do, which is the reason it exists. No caller is known to implement it.
- **`log` is the natural logarithm,** as the array API and NumPy name it, though `std.math` calls it `ln`.
- **No `Result`**: no input fails; out-of-domain values give NaN, as the design rules for floats.
- **A new module, `math.la`**, so each family of functions has its own file.

## TESTS

In `test/math_test.la`:

- [ ] Each function on ordinary values, against NumPy's results.
- [ ] `sqrt` of a negative, of `-0.0` and of `inf`; `log` of `0.0`, `-0.0`, a negative and `inf`; `exp` of `1000.0` and `-inf`.
- [ ] `floor` and `ceil` of halves on both sides of zero, of `-0.5` giving `-1.0` and `-0.0`, and of `inf` and `-inf`.
- [ ] NaN gives NaN from each.
- [ ] A 2-D shape, a 0-D array and an empty array keep their shapes.

## ACCEPTANCE

- [ ] The five functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
