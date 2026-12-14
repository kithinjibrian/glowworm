## FEATURE: Divide integer arrays rounding down, with `floor_divide`, and division by zero an error

## OBJECTIVE

A caller divides integer arrays value by value, broadcasting, with the quotient rounded down as Python and NumPy round it. Dividing by zero, and the one quotient that doesn't fit, are errors naming where, never a crash.

```lugha
let a = gw.from([4], [7, -7, 7, -7])?;
let b = gw.from([4], [2, 2, -2, -2])?;
gw.floor_divide(a, b)?          // array([ 3, -4, -4,  3]): rounded down, not toward zero
gw.floor_divide(gw.arange(0, 6, 1)?, gw.full([], 3)?)?
                                // array([0, 0, 0, 1, 1, 1]): broadcasting

gw.floor_divide(a, gw.from([4], [1, 0, 1, 1])?)
                                // Err(DivisionByZero([1])): "division by zero at index [1]"
gw.floor_divide(gw.from([1], [i64.MIN])?, gw.from([1], [-1])?)
                                // Err(Overflow([0])): i64.MIN / -1 doesn't fit
gw.floor_divide(gw.full([2], 1.0)?, gw.full([2], 2.0)?)
                                // doesn't compile: floats use divide
```

## CONTEXT

- Read first: `src/arith.la`, `src/scalar.la`, `src/error.la`, `test/arith_test.la`, and the design's sections "Element types" and "Arithmetic".
- Changes `src/arith.la`, `src/scalar.la`, `src/error.la`, `src/lib.la`, `test/arith_test.la` and `test/error_test.la`.
- The design rules this builds:
  - **Integer division is the array API's `floor_divide`**, which rounds down, not toward zero as Lugha's `/` does, and refuses division by zero.
  - **Integer arithmetic on values is checked**, returning an error naming the position that failed.
  - **Arithmetic is named functions returning a `Result`**, broadcasting.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- A new `public interface Integer`, implemented for `i64`, with no methods: it marks the types `floor_divide` accepts, as `Float` marks `divide`'s.
- `public fun floor_divide<T: Scalar + Integer + Num>(a: NdArray<T>, b: NdArray<T>): Result<NdArray<T>, ArrayError>`, broadcasting: each value is the largest integer not above the true quotient.
- A divisor of zero is a new variant, `DivisionByZero(i64[])`, holding the result's index: `"division by zero at index [1]"`.
- A quotient that doesn't fit (`i64.MIN` divided by `-1`) is `Overflow`, as from the other arithmetic.
- Of several failing positions, the first in row-major order is reported, whichever kind it is.
- Shapes that can't be broadcast are `ShapeMismatch`.
- Export `floor_divide` and `Integer`; doc comments; add them to the changelog.

### Must NOT Do

- **No float `floor_divide`.** The array API defines one (`floor(a / b)`), but floats have `divide`, and their rounding functions (`floor` and the rest) come with the float functions' PRP, where the two can be built together.
- **No `remainder`**, the partner that takes the sign of the divisor: its own PRP.
- **No `%` or `/` operators on integer arrays**: integers have no operators, as the design decides.

## DESIGN

Lugha's `/` on integers rounds toward zero and `%` takes the sign of the dividend. `floor_divide` takes the quotient `q = x / y` and the remainder `r = x % y`, and when `r` isn't zero and has the other sign from `y`, the true quotient lies between `q - 1` and `q`, so it gives `q - 1`. `q - 1` can't overflow there: `q` is above `i64.MIN` whenever a remainder is left. These use the `==`, `<`, `/` and `%` that `Num` gives, and `Scalar`'s `zero()` and `one()`. A scratch program built this way gave 3, −4, −4, 3 and −2 for 7/2, −7/2, 7/−2, −7/−2 and 6/−3, and refused division by zero.

Before dividing, a divisor equal to zero gives `DivisionByZero`; a dividend whose negation doesn't fit (`checked_neg` gives `None`) divided by minus one gives `Overflow`. Lugha panics on both, so neither division is ever made.

Each position's outcome (a value, division by zero, or overflow) is computed through `zip_with`, then one pass reports the first failure with its index, as `add` reports its first overflow.

## CALLS MADE IN DISCOVERY

- **`floor_divide` is for integers only**, marked by a new `Integer` interface, the counterpart of `Float`: see Must NOT Do. Alternative: every `Scalar`, which would need a float rounding path now.
- **`DivisionByZero` is its own variant**, not `Overflow`: the two have different causes, and a caller fixing one needs to know which. NumPy returns 0 with a warning for integer division by zero; the array API leaves it to the library; glowworm refuses it, as it refuses every value it can't compute.
- **`Integer` arrives empty, like `Float`**: the operations come from `Num` and `Scalar`, so a marker is all `floor_divide` needs.
- **No new `Scalar` method**: zero, one and `checked_neg` already detect both failures, so callers' own `Scalar` types don't break this time.

## TESTS

In `test/arith_test.la`:

- [ ] `floor_divide` rounds down in all four sign combinations: 7/2, −7/2, 7/−2, −7/−2.
- [ ] Exact division keeps its quotient, including a negative one: 6/3, −6/3, 6/−3.
- [ ] `floor_divide` broadcasts a 0-D divisor over a `[6]` array, and a `[3]` row against a `[2, 3]` array.
- [ ] A zero divisor is `DivisionByZero` with its index, including a zero 0-D divisor broadcast to `[2, 2]`, at `[0, 0]`.
- [ ] `i64.MIN` divided by `-1` is `Overflow`; `i64.MIN` divided by `1` and by `2` are fine.
- [ ] With an overflow before a zero divisor in row-major order, the overflow is reported, and the other way round.
- [ ] Shapes that don't broadcast are `ShapeMismatch`.
- [ ] Empty and 0-D arrays work.

In `test/error_test.la`:

- [ ] `DivisionByZero` prints its message.

## ACCEPTANCE

- [ ] `floor_divide` behaves as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
