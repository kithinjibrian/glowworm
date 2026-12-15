## FEATURE: Take the remainder of integer division with `remainder`, signed like the divisor

## OBJECTIVE

A caller takes, value by value and broadcasting, what is left after `floor_divide`: the remainder with the sign of the divisor, as Python's `%` gives it, so `floor_divide(a, b) * b + remainder(a, b)` is `a`. Dividing by zero is an error naming where, never a crash.

```lugha
let a = gw.from([4], [7, -7, 7, -7])?;
let b = gw.from([4], [2, 2, -2, -2])?;
gw.remainder(a, b)?             // array([ 1,  1, -1, -1]): the divisor's sign
gw.remainder(gw.arange(0, 6, 1)?, gw.full([], 3)?)?
                                // array([0, 1, 2, 0, 1, 2]): broadcasting
gw.remainder(gw.from([1], [i64.MIN])?, gw.from([1], [-1])?)?
                                // array([0]): fits, though i64.MIN / -1 doesn't

gw.remainder(a, gw.from([4], [1, 0, 1, 1])?)
                                // Err(DivisionByZero([1]))
```

## CONTEXT

- Read first: `src/arith.la` (`floor_divide`, `floor_quotient`, `Quotient`), `test/arith_test.la`, and the design's section "Arithmetic".
- Changes `src/arith.la`, `src/lib.la` and `test/arith_test.la`.
- The design rules this builds:
  - **Integer division is the array API's `floor_divide`**, and `remainder` is its partner, with the result's sign that of the divisor.
  - **Integer arithmetic on values is checked**: a division by zero returns an error naming the position.
  - **Arithmetic is named functions returning a `Result`**, broadcasting.
  - **Names follow the array API standard**: `remainder`.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `public fun remainder<T: Scalar + Integer + Num>(a: NdArray<T>, b: NdArray<T>): Result<NdArray<T>, ArrayError>`, broadcasting: each value is `x - floor_divide(x, y) * y`, which is zero or has the sign of `y`, and is smaller in size than `y`.
- A divisor of zero is `DivisionByZero` holding the result's index, the first in row-major order.
- `i64.MIN` by `-1` gives `0`: the remainder fits, though the quotient doesn't.
- Shapes that can't be broadcast are `ShapeMismatch`.
- Export `remainder`; doc comment; add it to the changelog.

### Must NOT Do

- **No float `remainder`**, as there is no float `floor_divide` yet: the two arrive together, with their own rules for infinity and the sign of zero.
- **No `%` operator** on arrays: integers have no operators.
- No `fmod` (the remainder with the dividend's sign): not in the array API.

## DESIGN

`remainder` goes through `zip_with` with a helper beside `floor_quotient`, giving a `Quotient`, so the first failure's index is reported as `floor_divide` reports it. The helper refuses a zero divisor, gives zero for a divisor of minus one (Lugha panics on `i64.MIN % -1`, and every integer divided by minus one leaves nothing), and otherwise takes Lugha's `%`, which has the dividend's sign, adding the divisor when that sign differs from the divisor's and the remainder isn't zero. Adding can't overflow: the two have opposite signs.

## CALLS MADE IN DISCOVERY

Checked against NumPy 2.5.5:

- **The divisor's sign**, as NumPy, Python and the array API give it: `7 % -2` is `-1`, `-7 % 2` is `1`.
- **Division by zero is an error**, as `floor_divide` decides; NumPy gives 0 with a warning.
- **`i64.MIN` by `-1` gives 0**, as NumPy does; no overflow error, since the remainder fits.
- **Integers only, for now**: see Must NOT Do.

## TESTS

In `test/arith_test.la`:

- [ ] `remainder` in all four sign combinations: 7 and −7 by 2 and −2.
- [ ] Exact division gives 0: 6 and −6 by 3 and −3.
- [ ] `floor_divide(a, b) * b + remainder(a, b)` gives `a` back.
- [ ] Broadcasting a 0-D divisor, and a row against a `[2, 3]` array.
- [ ] `i64.MIN` by `-1` gives 0; `i64.MIN` by 3 gives 1; `i64.MAX` by −2 gives −1.
- [ ] A zero divisor is `DivisionByZero` at its index, also broadcast from 0-D.
- [ ] Shapes that don't broadcast are `ShapeMismatch`; empty and 0-D arrays work.

## ACCEPTANCE

- [ ] `remainder` behaves as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
