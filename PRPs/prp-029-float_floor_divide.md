## FEATURE: `floor_divide` and `remainder` for floats, with NumPy's rules

## OBJECTIVE

`floor_divide` and `remainder` take float arrays as well as integer ones, giving exactly what NumPy gives: the quotient rounded down and the remainder with the divisor's sign, and NumPy's answers for infinity, NaN, a zero divisor and the sign of zero. For floats nothing fails: a zero divisor gives infinity or NaN, as IEEE 754 says.

```lugha
let a = gw.from([4], [7.0, -7.0, 7.0, -7.0])?;
let b = gw.from([4], [2.0, 2.0, -2.0, -2.0])?;
gw.floor_divide(a, b)?     // array([ 3., -4., -4.,  3.])
gw.remainder(a, b)?        // array([ 1.,  1., -1., -1.])

let inf = 1.0 / 0.0;
gw.floor_divide(gw.from([3], [5.0, 0.0, -0.0])?, gw.from([3], [0.0, 0.0, 1.0])?)?
                           // array([inf, nan, -0.]): no error for floats
gw.remainder(gw.from([2], [1.0, -1.0])?, gw.full([], inf)?)?
                           // array([ 1., inf]): as NumPy gives
gw.floor_divide(gw.from([1], [7])?, gw.from([1], [0])?)
                           // Err(DivisionByZero([0])): integers as before
```

## CONTEXT

- Read first: `src/arith.la` (`floor_divide`, `remainder`, `floor_quotient`, `floor_remainder`, `Quotient`), `src/scalar.la` (`Integer`), `test/arith_test.la`, and the design's section "Arithmetic".
- Changes `src/scalar.la`, `src/arith.la`, `src/lib.la`, `docs/design.md`, `CHANGELOG.md` and `TODO.md`; adds tests to `test/arith_test.la`, or a new `test/floor_divide_test.la` if that passes 500 lines.
- The design rules this builds:
  - **Integer division is `floor_divide`**, rounding down, and `remainder` is its partner with the divisor's sign.
  - **Integer arithmetic is checked**; **float operations need no check**: they give `inf` or `NaN`, as IEEE 754 says.
  - **No specialisation**: what differs between element types goes through an interface's methods.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- **A public interface `FloorDivisible: Scalar + Num`** replaces `Integer` as the bound of `floor_divide` and `remainder`, with two methods:
  - `floor_quotient(self, y): Option<Self>`: `self` divided by `y`, rounded down; `None` when it can't be worked out.
  - `floor_remainder(self, y): Option<Self>`: what that division leaves, with `y`'s sign; `None` when it can't be worked out.
  - Their default bodies are today's integer rules: `None` for a zero divisor, and for the quotient of the lowest value by −1; a remainder of 0 for −1.
  - `impl FloorDivisible for i64 {}` uses the defaults; `f64` gives NumPy's rules and never `None`.
- **`floor_divide` and `remainder`** take `T: FloorDivisible`. A `None` is `DivisionByZero` when the divisor is zero, else `Overflow`, at the first such index, as now.
- **`f64` follows NumPy's `npy_divmod`, `npy_floor_divide` and `npy_remainder`**, ported line by line:
  - A zero divisor: the quotient is `x / y` and the remainder `fmod(x, y)` (NaN).
  - Otherwise `mod = fmod(x, y)` and `div = (x − mod) / y`. A non-zero `mod` whose sign differs from `y`'s gets `y` added and takes 1 from `div`; a zero `mod` takes `y`'s sign. A non-zero `div` is floored, adding 1 back if the floor is more than 0.5 below it; a zero `div` takes the sign of `x / y`.
- `Integer` is removed: a caller's own integer type writes `impl gw.FloorDivisible for T {}` instead, which the changelog says.
- Doc comments updated; the design and the changelog updated; the item removed from `TODO.md`.

### Must NOT Do

- No change to integer results or errors: every existing test passes unchanged.
- No `divmod` function giving both at once: the array API has none.
- No `fmod` (the remainder with the dividend's sign): not in the array API.

## DESIGN

`FloorDivisible`'s default bodies move today's `floor_quotient` and `floor_remainder` from `arith.la` into `scalar.la`, returning `Option`. `arith.la` keeps `Quotient` and turns each `None` into `ByZero` or `TooBig` by checking the divisor against zero, so the reporting through `all_quotients` is unchanged.

For `f64`, a package function `divmod(x, y): (f64, f64)` ports `npy_divmod`, using Lugha's float `%`, which is C's `fmod`. "Takes the sign of" is `copysign(0, v)`: `-0.0` when `v` is below zero or is `-0.0` (`1.0 / v < 0.0`), else `0.0`. `floor_quotient` and `floor_remainder` handle a zero divisor first, as NumPy does, then call `divmod`.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5 on 23 pairs, including every edge below:

- **NumPy's algorithm, ported exactly**, not `floor(x / y)`: `x / y` rounds before the floor, so `floor(0.5 / 0.1)` would give 5 where NumPy gives 4 (0.1 is a little more than a tenth), breaking `floor_divide(a, b) * b + remainder(a, b) ≈ a`.
- **NumPy's quirks kept**: `-1.0 // inf` is `-1.`, and `-1.0 % inf` is `inf`; `inf // 1.0` and `inf % 1.0` are `nan`; `1e300 // 1e-300` is `inf`. Matching NumPy is the rule, and these follow from its algorithm.
- **No error for floats, even for a zero divisor**: float operations follow IEEE 754, as `divide` does; integers keep `DivisionByZero`.
- **One interface with the integer rules as defaults**, not two functions: Lugha can't specialise a generic function for floats, and an interface may require `Num` and use its operators in default bodies (checked with a probe). An integer type needs only an empty impl, as with `Integer` now.
- **`Integer` is replaced, not kept beside it**: it was only `floor_divide`'s bound, and keeping both would leave a marker that no function uses.

## TESTS

Each expected result from NumPy:

- [ ] Floats in all four sign combinations, and exact divisions, for both functions.
- [ ] Signed zeros: `-0.0 // 1.0` is `-0.`, `0.0 // -1.0` is `-0.`, and the remainders' signs.
- [ ] Infinite divisors and dividends: `±1.0` by `±inf`, `±inf` by 1.0, `inf` by `inf`.
- [ ] Zero divisors: `5.0 / 0.0`, `0.0 / 0.0`, `-1.0 / -0.0`, giving no error.
- [ ] NaN in either place.
- [ ] Rounding that `floor(x / y)` gets wrong: `0.5 // 0.1` is `4.` with remainder `0.09999999999999998`; `0.1 // 0.01` is `10.`; `1e300 // 1e-300` is `inf`.
- [ ] Broadcasting, `ShapeMismatch`, and empty and 0-D float arrays.
- [ ] Every existing integer test passes unchanged.

## ACCEPTANCE

- [ ] Float `floor_divide` and `remainder` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
