## FEATURE: Add, subtract, multiply, divide and negate arrays, broadcasting, with integer overflow as an error

## OBJECTIVE

A caller does arithmetic on whole arrays, value by value, with shapes broadcast as in `zip_with`. Integer arithmetic that would overflow is an error naming where, never a crash; float arithmetic follows IEEE 754.

```lugha
let a = gw.reshape(gw.arange(1, 7, 1)?, [2, 3])?;   // [[1, 2, 3], [4, 5, 6]]
let row = gw.arange(0, 30, 10)?;                    // [0, 10, 20]
gw.add(a, row)?                  // array([[ 1, 12, 23],
                                 //        [ 4, 15, 26]])
gw.subtract(a, row)?             // array([[  1,  -8, -17],
                                 //        [  4,  -5, -14]])
gw.multiply(a, a)?               // array([[ 1,  4,  9],
                                 //        [16, 25, 36]])
gw.negative(a)?                  // array([[-1, -2, -3],
                                 //        [-4, -5, -6]])

let big = gw.from([2], [1, i64.MAX])?;
gw.add(big, gw.ones<i64>([2])?)  // Err(Overflow([1])): "arithmetic overflowed at index [1]"
gw.negative(gw.from([1], [i64.MIN])?)   // Err(Overflow([0]))

let x = gw.linspace(1.0, 4.0, 4)?;      // [1.0, 2.0, 3.0, 4.0]
gw.divide(x, gw.full([4], 2.0)?)?       // array([0.5, 1.0, 1.5, 2.0])
gw.divide(x, gw.zeros<f64>([4])?)?      // array([inf, inf, inf, inf]): floats aren't checked
gw.divide(a, a)                         // doesn't compile: integers have no divide yet

gw.add(a, gw.zeros<i64>([2])?)          // Err(ShapeMismatch([2, 3], [2]))
```

## CONTEXT

- Read first: `src/scalar.la`, `src/elementwise.la`, `src/broadcast.la`, `src/error.la`, `test/create_test.la`, and the design's sections "Element types" and "Arithmetic".
- Adds `src/arith.la` and `test/arith_test.la`; changes `src/scalar.la`, `src/error.la`, `src/lib.la`, `test/create_test.la` and `test/error_test.la`.
- The design rules this builds:
  - **Arithmetic is named functions returning a `Result`**, `add(a, b)` and the rest, combining arrays by broadcasting.
  - **Integer arithmetic on values is checked** through `Scalar`'s checked forms, returning an error naming the position that failed. Float arithmetic isn't checked: it gives `inf` or `NaN`.
  - **`Float` sits beside `Scalar`** for what only floats have.
  - **Names follow the array API standard**: `add`, `subtract`, `multiply`, `divide`, `negative`.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `Scalar` gains `checked_add`, `checked_sub` and `checked_mul`, each `(self, other: Self): Option<Self>`, giving `None` when the result doesn't fit. For `i64` they are Lugha's own; for `f64` they always give `Some`.
- A new `public interface Float`, implemented for `f64`, with no methods yet: it marks the types `divide` accepts. `sqrt`, `exp` and the rest come with their PRP.
- In `src/arith.la`, each `public` and documented:
  - `add<T: Scalar>(a, b)`, `subtract<T: Scalar>(a, b)` and `multiply<T: Scalar>(a, b)`, each `Result<NdArray<T>, ArrayError>`, broadcasting.
  - `negative<T: Scalar>(a): Result<NdArray<T>, ArrayError>`, as zero minus each value, so `i64.MIN` is refused.
  - `divide<T: Scalar + Float + Num>(a, b): Result<NdArray<T>, ArrayError>`, broadcasting; IEEE 754 division, so dividing by zero gives `inf`, `-inf` or `NaN`.
- A new variant `Overflow(i64[])`, holding the index in the result where a value didn't fit: `"arithmetic overflowed at index [1]"`. When several do, the first in row-major order.
- Shapes that can't be broadcast are `ShapeMismatch`, as from `zip_with`.
- Update `Cents` in `test/create_test.la`, which implements `Scalar`, with the three new methods.
- Export the five functions and `Float`; add them to the changelog, marking that `Scalar` gained methods a caller's own implementation must add.

### Must NOT Do

- **No integer `divide`.** The array API's `divide` is true division, giving a float for integers, and glowworm doesn't promote types. Integer division is the array API's `floor_divide` (rounding down, not toward zero as Lugha's `/` does), with division by zero as an error: its own PRP.
- **No operators** (`a * 2.0`, `-a`): the next PRP.
- No comparisons, `maximum`, `where` or float functions: later PRPs.

## DESIGN

Each function is `zip_with` (or `map` for `negative`) with a function giving `Option<T>` from `Scalar`'s checked form, followed by one pass over the results: the first `None` becomes `Overflow` with its index, worked out from its flat position by the result's row-major strides; otherwise the values are unwrapped into the result. Broadcasting and its errors come from `zip_with` unchanged. `divide` uses Lugha's `/`, which `Num` provides and `Float` restricts to floats.

All of this was checked by compiling a scratch program: `Scalar`'s methods may share their names with Lugha's own `checked_add` and call them; `i64.MAX + 1` and `0 - i64.MIN` give `None`; float division by zero gives `inf`, `-inf` and `NaN`; and `divide` on `i64` is refused at compile time (E0422).

## CALLS MADE IN DISCOVERY

- **`divide` is for floats only**, and integer division waits for `floor_divide`: see Must NOT Do. Truncating integer division under the array API's name would give `-7 / 2 = -3` where every NumPy user expects `-3.5`. Alternative: `divide` for every `Scalar`, with the element type's own division.
- **`Float` arrives empty**, as a marker. The design gives it `sqrt` and the rest; each comes with the PRP that uses it.
- **`negative` is zero minus the value**, so it needs no new `Scalar` method and refuses `i64.MIN` through `checked_sub`.
- **`Scalar` gains methods, which breaks a caller's own implementation** until they add them. glowworm has no outside users yet, so that is accepted now rather than split into a second interface later.
- **One variant, `Overflow`, for every operation**, holding the result's index: the message says where, and the caller knows which function they called. Alternative: a variant per operation.
- **The first overflow in row-major order is reported**, not all of them: one error per call, like every other glowworm function.
- **Checked results go through an array of `Option`s**, one per value, reusing `zip_with`'s broadcasting. The design's faster walker can replace it without changing what callers see.

## TESTS

In `test/arith_test.la`:

- [ ] `add`, `subtract` and `multiply` of two `[2, 3]` arrays, for `i64` and for `f64`.
- [ ] Each broadcasts a `[3]` row against a `[2, 3]` array, and a 0-D array against either side.
- [ ] Each refuses `[2, 3]` with `[2]` as `ShapeMismatch`.
- [ ] Overflow: `add` past `i64.MAX`, `subtract` past `i64.MIN`, and `multiply` past either, each as `Overflow` with the right index; with two overflowing positions, the first is reported.
- [ ] The index of an overflow is in the broadcast result's shape: a 0-D `i64.MAX` added to a `[2, 2]` array of ones overflows at `[0, 0]`.
- [ ] `f64` never overflows: `add` of `f64.MAX` to itself gives `inf`.
- [ ] `negative` of an `i64` array, of an `f64` one, and of `[i64.MIN]` as `Overflow([0])`.
- [ ] `divide` of `f64` arrays, broadcasting, and by zero giving `inf`, `-inf` and `NaN`.
- [ ] Empty and 0-D arrays work with every function.

In `test/create_test.la`:

- [ ] `Cents` still implements `Scalar` with the new methods, and `zeros<Cents>` still works.

In `test/error_test.la`:

- [ ] `Overflow` prints its message.

## ACCEPTANCE

- [ ] The five functions behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
