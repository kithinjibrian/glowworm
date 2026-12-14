## FEATURE: Use `+`, `-`, `*`, `/` and unary `-` between a float array and a single float

## OBJECTIVE

A caller writes everyday float formulas with operators: an array and one value of its element type, or the negation of an array. These keep the array's shape and can't overflow, so they can't fail and need no `Result`.

```lugha
let x = gw.linspace(0.0, 1.0, 5)?;   // [0.0, 0.25, 0.5, 0.75, 1.0]
x * 2.0                              // array([0.0, 0.5, 1.0, 1.5, 2.0])
x + 1.0                              // array([ 1.0, 1.25,  1.5, 1.75,  2.0])
x - 1.0                              // array([ -1.0, -0.75,  -0.5, -0.25,   0.0])
x / 4.0                              // array([   0.0, 0.0625,  0.125, 0.1875,   0.25])
-x                                   // array([ -0.0, -0.25,  -0.5, -0.75,  -1.0])
-(x * 2.0) + 1.0                     // operators chain

let mut y = x;
y *= 10.0;                           // compound assignment works too

x / 0.0                              // array([NaN, inf, inf, inf, inf]): IEEE 754
2.0 * x                              // doesn't compile: the float must be on the right
gw.arange(0, 3, 1)? * 2              // doesn't compile: integers use multiply()
```

## CONTEXT

- Read first: `src/array.la`, `src/scalar.la`, `src/arith.la`, and the design's section "Arithmetic".
- Changes `src/array.la`; adds `test/operators_test.la`.
- The design rules this builds:
  - **Operators between an array and a single value are allowed:** `a * 2.0`, `a + 1.0`, `a - 1.0`, `a / 2.0` and `-a` keep the array's shape, so they can't fail on shape. For floats they can't fail at all.
  - **These operators are for `Float` types only**; integers could overflow, and an operator can't return an error, so integers use the named functions.
  - **There are no operators between two arrays.**
- Open questions it depends on: none.

## REQUIREMENTS

### Must Do

- On `NdArray<T>` where `T: Float + Num`, implement Lugha's operator interfaces:
  - `Add<T>`, `Sub<T>`, `Mul<T>` and `Div<T>`: `a + k`, `a - k`, `a * k` and `a / k` give `a`'s shape with each value combined with `k`, the array on the left.
  - `Neg`: `-a` gives each value negated.
- Each follows IEEE 754: no checks, so dividing by `0.0` gives infinity or NaN, and negating `0.0` gives `-0.0`.
- Doc comments on each impl; add them to the changelog.

### Must NOT Do

- **No operators between two arrays**, as the design decides.
- **No operators on integer arrays**: the `Float` bound refuses them at compile time.
- **No float on the left** (`2.0 * a`): Lugha places an `impl` in the module of its interface or of its type, so `Mul<NdArray<f64>> for f64` would have to live in Lugha's standard library. Callers write `a * 2.0`.
- No `%`: the array API's `remainder` follows the sign of the divisor, unlike Lugha's `%`, so it needs its own PRP with the named function.

## DESIGN

The five impls go in `src/array.la`, since Lugha requires an `impl` of a standard-library interface to live in the module that declares the type. Each maps the values with Lugha's own operator and keeps the shape, which can't change, so the array can be built directly without checks.

`a *= 2.0`, `a += 1.0` and the others come from these impls; Lugha builds compound assignment from the operator.

All of this was checked by compiling a scratch package: the generic `Float + Num` impls, chaining, `*=` on a `let mut` array, and both refusals, `2.0 * a` (E0404) and an `i64` array (E0422).

## CALLS MADE IN DISCOVERY

- **The bound is `Float + Num`, not `f64` alone**: Lugha rejects an impl on one instance of a generic type (`NdArray<f64>`, E0214), and the bound admits any float type glowworm later supports, such as `f32`.
- **The operators live in `array.la`**: Lugha's rule for where an impl lives leaves no choice. They add about 40 lines, keeping it near 200.
- **No `Result`, no checks**: the shape can't change and floats can't overflow, so there is nothing to refuse.
- **Compound assignment isn't separately implemented**: it already works through the operators.

## TESTS

In `test/operators_test.la`:

- [ ] `a * k`, `a + k`, `a - k` and `a / k` on a 1-D and a 2-D float array keep the shape and combine each value.
- [ ] `-a` negates every value, and `-0.0` comes from `-` of `0.0`.
- [ ] Operators chain: `-(x * 2.0) + 1.0`.
- [ ] Compound assignment: `y *= 10.0` and `y += 1.0` change `y` and leave an earlier copy unchanged.
- [ ] Dividing by `0.0` gives `inf`, `-inf` and `NaN` where IEEE 754 says.
- [ ] 0-D and empty arrays keep their shapes.
- [ ] The operators agree with the named functions: `x * 2.0` equals `multiply(x, full_like(x, 2.0))`, and `-x` equals `negative(x)`.

## ACCEPTANCE

- [ ] The operators behave as in the objective
- [ ] `lughac test` passes; `lughac fmt --check` is clean
- [ ] Every `public` item documented; CHANGELOG, TODO and CLAUDE.md updated where they change
