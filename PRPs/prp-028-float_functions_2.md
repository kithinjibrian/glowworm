## FEATURE: More float functions: `round`, `trunc`, `abs`, `pow`, `log10` and trigonometry

## OBJECTIVE

A caller rounds, truncates, takes absolute values, raises to powers, takes base-10 logarithms and works with angles, value by value, with the array API's names and NumPy's results, including its rounding of halves to even and its edge cases for NaN, infinity and the sign of zero.

```lugha
let x = gw.from([5], [-2.5, -0.5, 0.5, 1.5, 2.7])?;
gw.round(x)         // array([-2., -0.,  0.,  2.,  3.]): halves to even
gw.trunc(x)         // array([-2., -0.,  0.,  1.,  2.])
gw.abs(x)?          // array([2.5, 0.5, 0.5, 1.5, 2.7])
gw.abs(gw.from([3], [-3, 0, 4])?)?          // array([3, 0, 4]): integers too
gw.abs(gw.from([1], [i64.MIN])?)            // Err(Overflow([0]))

gw.pow(gw.from([3], [2.0, 9.0, -8.0])?, gw.full([], 0.5)?)?
                    // array([1.41421356, 3.        ,        nan]): broadcasting
gw.log10(gw.from([3], [100.0, 0.0, -1.0])?) // array([  2., -inf,  nan])
gw.sin(gw.linspace(0.0, 3.0, 4)?)           // array([0.        , 0.84147098, 0.90929743, 0.14112001])
gw.atan2(gw.from([2], [1.0, -1.0])?, gw.from([2], [-1.0, -1.0])?)?
                    // array([ 2.35619449, -2.35619449])
```

## CONTEXT

- Read first: `src/math.la`, `src/scalar.la` (`Float`), `src/arith.la` (`negative`, `divide`), `test/math_test.la`, and the design's section on arithmetic and float functions.
- Changes `src/scalar.la`, `src/math.la`, `src/arith.la`, `src/lib.la`, `docs/design.md`, `CHANGELOG.md` and `TODO.md`; adds tests to `test/math_test.la` and `test/arith_test.la`.
- The design rules this builds:
  - **Float functions can't fail**: outside a function's domain a value gives NaN or infinity, as IEEE 754 says, so they return an array, not a `Result`.
  - **Functions of two arrays broadcast** and return a `Result` for `ShapeMismatch`.
  - **Integer arithmetic is checked**: a result that doesn't fit is `Overflow` at its index.
  - **Names follow the array API standard.**
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **`Float` gains** `round` (halves to even), `trunc`, `pow(self, y)`, `log10`, `sin`, `cos`, `tan`, `atan` and `atan2(self, x)`, implemented for `f64` through `std.math`.
- **One array in, one array out** (`<T: Float>`, in `math.la`): `round`, `trunc`, `log10`, `sin`, `cos`, `tan` and `atan`.
- **Two arrays, broadcasting** (`<T: Float>`, returning `Result`): `pow(a, b)` and `atan2(y, x)`.
- **`abs<T: Scalar + Num>`** in `arith.la`, beside `negative`, for integers and floats, returning `Result`:
  - a negative value is negated, checked, so `i64.MIN` is `Overflow` at its index;
  - zero gives `T.zero()`, so `-0.0` gives `0.0`, as in NumPy;
  - NaN stays NaN.
- **Their results are NumPy's:** `round(-0.5)` is `-0.`, `trunc(-0.5)` is `-0.`, `pow(0.0, -1.0)` is `inf`, `pow(-0.0, -1.0)` is `-inf`, `pow(1.0, nan)` is `1.`, `pow(nan, 0.0)` is `1.`, `log10(0.0)` is `-inf`, `log10(-1.0)` is `nan`.
- Export them all; a doc comment each; update the design and the changelog; remove the item from `TODO.md`.

### Must NOT Do

- **No `asin`, `acos`, hyperbolics, `log2`, `log1p` or `expm1`:** Lugha's `std.math` lacks them, and building them from the functions it has wouldn't give NumPy's results to the last bit. They wait for the standard library.
- **No `decimals` for `round`:** the array API's `round` has none, and NumPy's scales by a power of ten, which isn't exact.
- **No integer `pow`:** its rules (negative exponents, overflow) are their own piece.
- No `sign`, `hypot` or degree conversions: not asked for yet.

## DESIGN

**`round`.** `std.math.round` takes halves away from zero. Where it lands exactly half a unit from the value, the value was a half, and the even neighbour is twice the rounded half value: `if abs(r - x) == 0.5 { 2.0 * round(x / 2.0) } else { r }`. Both steps are exact: `r - x` is exact for neighbours, and halving a float is exact for any value that can be a half. The sign of zero is kept.

**`trunc`** is `floor` for values not below zero and `ceil` below, so `-0.5` gives `-0.0` and NaN and infinity pass through.

**`atan`** is `atan2(x, 1.0)`, which `std.math`'s `atan2` works out as the arctangent of `x` itself; it matched NumPy's `arctan` to the bit on every value tried.

**`abs`** uses `Scalar` and `Num`: `x == zero` gives zero, `x < zero` gives `x.checked_neg()`, anything else (positive, NaN) is kept, collected through `all_fit` as `negative` does. Lugha's own `math.abs` keeps the sign of `-0.0`, so it isn't used.

**`pow` and `atan2`** go through `zip_with`, as `divide` does.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5, comparing bits:

- **`std.math` gives NumPy's results exactly**: `sin`, `cos`, `tan`, `log10`, `pow` at 8 values each, `atan2(x, 1.0)` against `arctan`, and the edge cases above all matched bit for bit, since both use the platform's maths library. Tests compare printed results, which show 8 decimals, so they don't depend on the last bit.
- **`round` rounds halves to even**, as NumPy and the array API do, not away from zero as Lugha's does.
- **`abs` covers integers too**, since a caller would expect it to, and it costs one checked negation; it returns a `Result` for `i64.MIN`, as `negative` does, even though floats can't fail.
- **`atan` is included, `asin` and `acos` are not**: `atan` comes out of `atan2` exactly, while `asin(x)` as `atan2(x, sqrt(1 - x²))` loses bits near ±1.

## TESTS

In `test/math_test.la`, each expected result from NumPy:

- [ ] `round` on halves (−2.5, −1.5, −0.5, 0.5, 1.5, 2.5, 3.5), on 0.49999999999999994, on a large whole number, and on −0.4, −0.0, `inf` and `nan`.
- [ ] `trunc` on positive and negative fractions, −0.5, −0.0, `inf` and `nan`.
- [ ] `log10` on powers of ten, 0, a negative and `inf`.
- [ ] `sin`, `cos`, `tan` and `atan` on a `linspace`, and on 0, `inf` and `nan`.
- [ ] `pow`: square roots by broadcasting 0.5, a negative base with a fractional power, the zero and NaN cases above, and `ShapeMismatch`.
- [ ] `atan2` in all four quadrants, with signed zeros, broadcasting, and `ShapeMismatch`.
- [ ] Empty and 0-D arrays for one unary and one binary function.

In `test/arith_test.la`:

- [ ] `abs` of integers, of floats with −0.0 and NaN, of `i64.MIN` (`Overflow` at its index), and of an empty and a 0-D array.

## ACCEPTANCE

- [ ] The functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
