## FEATURE: Make arrays filled with one value: `full`, `zeros`, `ones` and their `_like` forms, with a `Scalar` interface for zero and one

## OBJECTIVE

A caller makes an array of a shape without writing out its values: filled with a value they give, with zeros, or with ones, or shaped like an array they already have.

```lugha
gw.full([2, 3], 7)?            // array([[7, 7, 7],
                               //        [7, 7, 7]])
gw.full([2], true)?            // any element type: array([true, true])
gw.zeros<f64>([2, 2])?         // array([[0.0, 0.0],
                               //        [0.0, 0.0]])
let o: gw.NdArray<i64> = gw.ones([3])?;   // array([1, 1, 1])
gw.zeros<i64>([])?             // array(0)
gw.zeros<i64>([0, 4])?         // array([], shape=[0, 4])
gw.full([-1, 2], 0)            // Err(NegativeDimension([-1, 2]))
gw.zeros<i64>([4294967296, 4294967296])   // Err(ShapeTooLarge(…))

let a = gw.from([2, 3], [1, 2, 3, 4, 5, 6])?;
gw.zeros_like(a)               // array([[0, 0, 0],
                               //        [0, 0, 0]]), no Result
gw.full_like(a, 9)             // same shape, all 9

// A caller's own type can be a Scalar:
impl gw.Scalar for Money { fun zero(): Money = …; fun one(): Money = …; }
gw.zeros<Money>([2])?
```

## CONTEXT

- Read first: `src/array.la`, `src/lib.la`, and the design's sections "Making an array", "Element types" and "What an array is".
- Adds `src/scalar.la`, `src/create.la` and `test/create_test.la`; changes `src/array.la` and `src/lib.la`.
- The design rules this builds:
  - **The other ways to make an array (`full`, `zeros`, `ones` and the `_like` forms) run the same shape checks** as `from`.
  - **`Scalar` gives `zero()` and `one()`**, implemented for `i64` and `f64` first; other types when a use asks for them.
  - **The fields are private**: other modules use one package-visible constructor that trusts its caller.
  - **Names follow the array API standard**: `full(shape, fill_value)`, `zeros(shape)`, `ones(shape)`, `full_like(x, fill_value)`, `zeros_like(x)`, `ones_like(x)`.
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- `src/scalar.la`: `public interface Scalar { fun zero(): Self; fun one(): Self; }`, implemented for `i64` and `f64`.
- `src/create.la`, each `public` and documented:
  - `full<T>(shape: i64[], value: T): Result<NdArray<T>, ArrayError>`, for any `T`.
  - `zeros<T: Scalar>(shape: i64[]): Result<NdArray<T>, ArrayError>` and `ones<T: Scalar>`.
  - `full_like<T>(a: NdArray<T>, value: T): NdArray<T>`, `zeros_like<T: Scalar>(a: NdArray<T>): NdArray<T>` and `ones_like<T: Scalar>`.
- `full`, `zeros` and `ones` refuse a negative dimension and a shape too large to count, as `from` does, in the same order and with the same errors.
- In `array.la`, two package-visible functions the other modules build on:
  - `check_shape(shape): Result<i64, ArrayError>`: the negative and too-large checks, giving the number of values. `from` uses it too.
  - `trusted<T>(shape, values): NdArray<T>`: makes an array without checking; its caller must have.
- Export `Scalar` and the six functions from `src/lib.la`; add them to the changelog.

### Must NOT Do

- Don't add `Scalar`'s checked arithmetic yet: no function uses it until arithmetic, which adds it with its tests.
- Don't add `empty`. In NumPy it skips filling the values, which Lugha can't do; it would be `zeros` under another name.
- Don't add `arange`, `linspace` or `eye`: the next PRP.
- Don't implement `Scalar` for more types than `i64` and `f64`.

## DESIGN

`create.la` builds the values with `[value; count]`, after `check_shape` has given the count, and hands both to `trusted`. The `_like` forms take the shape from an array that already passed the checks, so they can't fail and return the array itself, not a `Result`.

`zeros` and `ones` call `T.zero()` and `T.one()`. A caller picks `T` by writing it (`gw.zeros<f64>(…)`) or by the type the result goes into (`let o: gw.NdArray<i64> = gw.ones(…)?`). Both, and another package implementing `gw.Scalar` for its own type, were checked by compiling and running a scratch package and a second package using it.

## CALLS MADE IN DISCOVERY

- **`full` takes any `T`; only `zeros` and `ones` need `Scalar`.** Filling with a given value needs nothing from the type, so `full([2], true)` works for `bool` and anything else. Alternative: bound every creator by `Scalar`.
- **The `_like` forms return the array, not a `Result`.** Their shape is already checked, so a `Result` would be an error that can't happen. Alternative: return `Result` for uniformity with the other creators.
- **`Scalar` is public, so callers can implement it** for their own types and bound their own generic code by it. Alternative: keep it package-visible, which would leave `zeros<T: Scalar>` with a bound callers can't name.
- **`check_shape` is split out of `from`**, so every way to make an array refuses the same shapes with the same errors, from one place. Alternative: repeat the checks in `create.la`.
- **`trusted` arrives now**, as the private-fields PRP planned, with `create.la` as its first user.
- **The creators go in `create.la`**, so `array.la` stays about the type, its checks and its values.
- **Too large to allocate is still not refused**, as the design states: `zeros<i64>([2^31, 2^31])` passes the checks and crashes allocating.

## TESTS

In `test/create_test.la`:

- [ ] `full` of `[2, 3]` with 7: every value is 7 and the shape is `[2, 3]`.
- [ ] `full` with a `bool` and with an `f64`.
- [ ] `zeros` and `ones` for `i64` and `f64`, chosen both by `<T>` and by the type of the result.
- [ ] 0-D: `zeros<i64>([])` is `array(0)`, `full([], 5)` is `array(5)`.
- [ ] Empty: `zeros<i64>([0, 4])` has shape `[0, 4]` and size 0.
- [ ] `full`, `zeros` and `ones` refuse `[-1, 2]` with `NegativeDimension` and `[2^32, 2^32]` with `ShapeTooLarge`.
- [ ] `full_like`, `zeros_like` and `ones_like` of a `[2, 3]` array have its shape and the right values, and the original is unchanged.
- [ ] A type defined in the test implements `gw.Scalar` and `zeros` fills with its zero.

Every existing `from` test still passes, now through `check_shape`.

## ACCEPTANCE

- [ ] The six functions and `Scalar` behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
